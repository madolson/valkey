# zset-bulk-load (HYPOTHESES.md row 58)

**VERDICT: WIN.** ZUNION 2 +40.0%, ZUNIONSTORE 2 +44.6% (10 rounds, 10/10 each, Mann-Whitney
p<0.001, paired p=0.002). ZINTER 2 (no step 2 in the INTER path) +0.8% and control zrange100 +0.3%
are flat. Control smembers -3.3% (p=0.015, 2/10) is NEUTRAL by rule: the same layout offset on
untouched code seen in pv-zsbp-1210-0229 (-2.6%) and HARNESS.md "Known gaps".

Branch `perf-zset-bulk-load`, stacked on `perf-zrange-fbtree-prefetch` (#277).
Base `6b4cbd814caf9edc6b5ec5c61160c270412ecda3` (#277 head), cand
`85b8e4aac71ebbd6faa0813fd22b3f287ab9995c` (code commit; this README is a later commit).

Pre-registered before r1 (2026-12-10 05:45 UTC): 10 rounds (brief), one discarded warm-up round
`zs-w`, run `pv-zsbl-1210-0540`. Targets zunion2, zinter2, zunionstore2; controls smembers,
zrange100. No extension. Plain builds (row 57 alignment not adopted in HARNESS.md).

## Change

ZUNION/ZUNIONSTORE step 2 (`t_zset.c` zunionInterDiffGenericCommand) used to insert each item of
the aggregated hashtable into the empty fbtree with `orderedIndexInsertItem`, a searched insert.
Now it collects the items into an array, sorts them and bulk-loads the tree:

- `orderedIndexSortItems` (`ordered_index.c`): sorts by the 8-byte sortable score prefix as a
  `uint64_t` (LSD radix, one byte per pass, skipping bytes every item shares), then qsort with
  `sdscmp` inside runs of equal score. The order is the index's own: packed items compare with
  `sdscmp`, whose first 8 bytes are the big-endian score key.
- `fbtreeBulkLoad` (`fbtree.c`): requires an empty tree and sorted input. Leaves: the fewest that
  hold the items, filled evenly (sizes differ by at most one), linked left to right. Inner levels
  built bottom-up the same way; anchors are children's high keys, `child_sizes`/`child_num_items`
  set, prefix and features from `updateCommonPrefix`/`recomputeFeatures`. Leftmost/rightmost leaf
  caches set. Every node with children has >= 2.
- ZINTER, ZDIFF and other paths are unchanged.

Behavior change: a ZUNIONSTORE result has fuller leaves (60-61 items) than incremental inserts
produce, so it uses less memory, and the first insert into each full leaf splits it.

## Profiles (EC2, `perf/pv-zsbl-1210-0540/`)

Bench `prof-base`/`prof-cand`, 60 s per workload, perf 30 s from 20 s in, before the A/B.
Main-thread inclusive shares:

| frame | zunion2 base | zunion2 cand | zunionstore2 base | zunionstore2 cand |
|---|---|---|---|---|
| orderedIndexInsertItem (old step 2) | 35.41% | 0.00% | 37.95% | 0.00% |
| orderedIndexSortItems | - | 10.79% | - | 12.99% |
| of which qsort (equal-score runs) | - | 5.95% | - | 6.66% |
| fbtreeBulkLoad | - | 0.85% | - | 1.11% |
| hashtableFindPositionForInsert (step 1) | (21.4% in pv-zsbp) | 28.11% | | 32.22% |
| zuiNext | | 15.86% | | 17.60% |
| IPC (perf stat) | 2.30 | 2.43 | 2.22 | 2.38 |

Gate: 35.4%/38.0% on base, above the brief's 10%. The bulk path runs (InsertItem 0%).
In this fill every score appears in both input zsets, so the union has ~600 runs of 2 equal
scores; qsort on each 2-item run costs ~6% (glibc msort setup), most of what the sort costs.

## A/B

Spec `pv-zs.yaml`: pv-zsbp's `pv-zs.yaml` plus zrange100 from #277's `pv-zr.yaml`. Fill
`fill_zr.py` unchanged (10000 BTREE zsets x 600 members of 26 B, scores a permutation of
0..599; 4000 sets x 1000).

`kit/bin/verdict.py $(ls zs-r*.results.json | sort -V) --targets zunion2,zinter2,zunionstore2` (`zs.verdict.md`):

| workload | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict |
|---|---|---|---|---|---|---|---|---|---|
| smembers | 10/10 | 25,063 | 24,236 | -3.30% | 0.015 | 0.033/0.014 | 2.655/2.735 | +3.0% | NEUTRAL |
| zinter2* | 10/10 | 17,293 | 17,439 | +0.84% | 0.043 | 0.015/0.008 | 3.223/3.195 | -0.9% | NEUTRAL |
| zrange100 | 10/10 | 119,528 | 119,858 | +0.28% | 0.739 | 0.024/0.009 | 0.719/0.719 | +0.0% | NEUTRAL |
| zunion2* | 10/10 | 2,769 | 3,876 | +39.95% | 0.000 | 0.019/0.018 | 18.351/13.171 | -28.2% | WIN |
| zunionstore2* | 10/10 | 3,019 | 4,365 | +44.61% | 0.000 | 0.018/0.008 | 16.983/11.799 | -30.5% | WIN |

VERDICT: WIN. drift: none.

`kit/bin/paired.py` (`zs.paired.md`): zunion2 +40.1%, zunionstore2 +44.6% (10/10, p=0.002);
smembers -3.3% (2/10, p=0.13), zinter2 +0.8%, zrange100 +0.6%. Every control's |delta| is below
half the target's. Paired verdict WIN.

## Correctness

- `make`: no warnings. clang-format 18.1.8: no changes.
- `make -C src test-unit` (gtest via `PKG_CONFIG_PATH=/usr/local/lib64/pkgconfig`): 993/993 passed,
  including new `FbtreeTest.BulkLoadRandom` (41 sizes 0..5000 incl. 0, 1, 60-62, 61^2+-1; ~1/3
  duplicates; validate, forward/backward order, `GetAtRank`/`GetIndexOfItem` for every rank,
  leaf count, then 400 mixed inserts/deletes against a sorted reference) and
  `OrderedIndexTest.SortAndBulkLoadMatchesInsert` (20 random sizes, scores from
  {-inf, -2.5, -1, -0.0, 0, 1, 1.5, 3, 1e300, inf}, same order as one-by-one insert).
- `./runtest --clients 4 --baseport 23400 --single unit/type/zset`: 389 ok, 0 err (final code).
- `diffcheck.py`: base vs cand servers on the desktop, 300 random rounds (1-4 keys, 0-3000
  members, score ties, WEIGHTS, AGGREGATE), 1200 comparisons of ZUNION/ZINTER WITHSCORES,
  ZUNIONSTORE/ZINTERSTORE + ZRANGE, ZRANK, later ZADD/ZREM and OBJECT ENCODING: all identical.

## Commands

```bash
RUN=pv-zsbl-1210-0540
./run.sh $RUN 85b8e4aac71ebbd6faa0813fd22b3f287ab9995c   # up, setup, prof base, prof cand, go (10), zs-w, ab.sh zs 10, collect, down
~/perf-valkey/kit/bin/verdict.py $(ls zs-r*.results.json | sort -V) --targets zunion2,zinter2,zunionstore2
~/perf-valkey/kit/bin/paired.py  $(ls zs-r*.results.json | sort -V) --targets zunion2,zinter2,zunionstore2
python3 diffcheck.py <base port> <cand port> 300
```

Spend: $3.31 actual (`vph cost`), worst case $6.48; rolling 24h worst case after: $282.24 of $1000.
