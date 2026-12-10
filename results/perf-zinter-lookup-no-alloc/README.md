# zinter-lookup-no-alloc (HYPOTHESES.md row 72)

**VERDICT: WIN.** ZUNION 2 +5.8%, ZINTERSTORE 2 +2.4%, ZINTER 2 +2.0% (10 rounds, 10/10 each,
Mann-Whitney p<0.001, paired p=0.002). Controls smembers +1.0% and zrange100 +0.1% flat. ZDIFF 2
-1.3% (0/10, paired p=0.002): under the -2% LOSS line, so NEUTRAL by rule, but consistent; see
"ZDIFF". The win is far below the brief's +10-15% guess: the removed copy overlapped with the
source-item and probe cache misses, which remain.

Branch `perf-zinter-lookup-no-alloc`, stacked on `perf-zset-bulk-load` (#280).
Base `b9ad9bdd230ac971a63341571d069164f7300edb` (#280 head), cand
`22e6eb1e2173c99ba62922c998187e49784a8de4` (code commit). No row 53/59 code. Plain builds.

## Pre-registration (written 2026-12-10 10:06 UTC, before zl-r1)

Run `pv-zila-1210-0952`. 10 rounds (brief), one discarded warm-up round `zl-w`, no extension, no
second A/B. Targets zinter2, zinterstore2, zunion2, zdiff2; controls smembers, zrange100.
zunionstore2 dropped for time (same code as zunion2 plus the store). Decision by verdict.py and
paired.py with HARNESS.md "Layout replication" (first measured round after 08:31 UTC). The A/B
starts automatically after the profiles (no manual go): the gate below is recorded, and a failed
gate would have made the verdict NEUTRAL without reading the A/B.

Gate (base profile, below): `zuiSdsFromValue` 17.2% of zinter2, above 5%: go.

## Change

`src/t_zset.c`: `zuiSdsFromValue` writes the lookup sds into the `zsetopval`'s private buffer
(`_buf`, grown from 32 to 64 B; it was unused) with `sdswrite` when it fits (members up to 60 B,
integers always), else `sdsnewlen` as before. The sds is only used for lookups and lives until the
next `zuiNext`. Result inserts in ZINTER, ZUNION (`orderedIndexItemCreate`) and ZDIFF algorithms 1
and 2 (`orderedIndexInsert`) take `(ele, len)` and copy, so they now read the same sds instead of
`zuiNewSdsFromValue` + `sdsfree`. ZRANDMEMBER's `zuiNewSdsFromValue` is unchanged. Before, a
ZINTER of two 600-member zsets did 600 malloc/free pairs, a ZUNION 1200.

## Profiles (EC2, `perf/pv-zila-1210-0952/`)

Bench `prof-base`/`prof-cand`, 60 s per workload, perf 30 s from 20 s in, before the A/B.
Main-thread inclusive shares:

| frame | zinter2 base | zinter2 cand | zunion2 base | zunion2 cand | zdiff2 base | zdiff2 cand |
|---|---|---|---|---|---|---|
| zuiSdsFromValue | 17.2% | 7.5% | 9.3% | 3.4% | 6.4% | 2.8% |
| sdsnewlen (all callers) | 16.7% | 0.0% | 16.1% | 8.3% (packScoreElement, the result item) | 9.9% | 4.1% |
| zuiDiscardDirtyValue | 4.7% | 0.0% | | | | |
| sdswrite | (in sdsnewlen) | 5.9% | | 3.4% | | 2.8% |
| instructions in 30 s (perf stat) | 39.9G | 30.4G | 49.5G | 46.7G | 51.2G | 48.3G |
| IPC | 2.18 | 1.65 | 2.44 | 2.30 | 2.62 | 2.43 |

The cand profile shows the path runs (no `sdsnewlen` under `zuiSdsFromValue`). zinter2 lost 24%
of its instructions but IPC fell 2.18 to 1.65: `sdswrite` now takes the source item's first-touch
miss that `sdsnewlen` used to take. Cand top self symbols: zinter2 `sdsType` 24.2% (all `sdslen`
<- `orderedIndexItemGetElement` <- `zuiNext`: source item miss), `findBucket` 16.8% (probe miss);
zunion2 `sdsType` 13.9% (same source miss). Both are rows 53/59/66's targets.

## A/B

Spec `pv-zl.yaml` (copy of row 58's `pv-zs.yaml`, workloads above, fill `fill_zr.py` unchanged:
10000 BTREE zsets x 600 members of 26 B, 4000 hashtable sets x 1000). Members are distinct across
zsets, so ZINTER/ZINTERSTORE results are empty (600 probes), ZDIFF returns all 600 of src[0]
(algorithm 1), ZUNION builds 1200.

`kit/bin/verdict.py $(cat zl.files) --targets zinter2,zinterstore2,zunion2,zdiff2` (`zl.verdict.md`),
hosts one c7i.4xlarge server, one c7i.8xlarge loadgen, AMI ami-024353d98924e8cab, kernel
6.18.65-133.194, drift: none:

| workload | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict |
|---|---|---|---|---|---|---|---|---|---|
| smembers | 10/10 | 23,944 | 24,173 | +0.96% | 0.043 | 0.014/0.010 | 2.767/2.743 | -0.9% | NEUTRAL |
| zdiff2* | 10/10 | 5,882 | 5,804 | -1.33% | 0.000 | 0.005/0.005 | 8.759/8.871 | +1.3% | NEUTRAL |
| zinter2* | 10/10 | 17,446 | 17,796 | +2.00% | 0.000 | 0.007/0.004 | 3.175/3.127 | -1.5% | WIN |
| zinterstore2* | 10/10 | 17,369 | 17,790 | +2.43% | 0.000 | 0.007/0.005 | 3.183/3.123 | -1.9% | WIN |
| zrange100 | 10/10 | 119,933 | 120,066 | +0.11% | 0.684 | 0.023/0.008 | 0.727/0.727 | +0.0% | NEUTRAL |
| zunion2* | 10/10 | 3,848 | 4,069 | +5.76% | 0.000 | 0.010/0.005 | 13.335/12.559 | -5.8% | WIN |

VERDICT: WIN.

`kit/bin/paired.py` (`zl.paired.md`):

| workload | rounds | median ratio | cand>base | p (Wilcoxon) | verdict |
|---|---|---|---|---|---|
| smembers | 10 | +1.05% | 8/10 | 0.0371 | NEUTRAL |
| zdiff2 (target) | 10 | -1.37% | 0/10 | 0.0020 | NEUTRAL |
| zinter2 (target) | 10 | +2.39% | 10/10 | 0.0020 | WIN |
| zinterstore2 (target) | 10 | +2.24% | 10/10 | 0.0020 | WIN |
| zrange100 | 10 | -0.17% | 5/10 | 0.8457 | NEUTRAL |
| zunion2 (target) | 10 | +6.29% | 10/10 | 0.0020 | WIN |

Paired WIN: every control's |delta| is under half of each winning target's (smembers 1.05% vs
1.12% for zinterstore2, the tightest). No LOSS anywhere, so "Layout replication" does not apply.

## ZDIFF

zdiff2 is -1.3% in 10/10 rounds. Not explained. The profile bench (one trial each) had it flat
(5,779 vs 5,774 ops/s) and cand spends less in the copy (6.4% to 2.8% for `zuiSdsFromValue`,
instructions -6%). Candidates, unmeasured: the code-layout offset (row 57 floor 1.25-1.92%), or the
32 B larger `zsetopval` memset per `zuiNext`. Reviewers should weigh it; reverting the ZDIFF
hunks alone keeps the ZINTER/ZUNION gain but was not measured.

## Correctness

- `make`: no warnings. clang-format 18.1.8: no changes.
- `./runtest --clients 4 --baseport 23000 --single unit/type/zset`: 389 ok, 0 err.
- Same suite under `--valgrind` (`make valgrind`): 389 ok, 0 err, no valgrind reports. ASan was the
  first choice; the gcc 7.3.1 ASan build segfaults on `valkey-server --version` before any command
  runs (environment, not this change), so valgrind was used.
- `diff_noalloc.py` (new; base vs cand servers on the desktop): 3 seeds x 20,000 random
  ZINTER/ZUNION/ZDIFF [WITHSCORES] and *STORE (+ ZRANGE and OBJECT ENCODING of dst), member lengths
  0-300 B crossing the 31/32 and 59-62 B buffer boundaries, integer members, listpack/BTREE zsets,
  intset/listpack/hashtable sets, WEIGHTS, AGGREGATE, repeated and missing keys: 0 mismatches.
- `results/perf-zinter-batched-find/diff_zinter.py`: 3 seeds x 20,000: 0 mismatches.
- `results/perf-zset-bulk-load/diffcheck.py`: 300 rounds, 1200 comparisons: identical.
- `make test-unit` not run: no data-structure code touched.

## Commands

```bash
RUN=pv-zila-1210-0952
./run.sh $RUN 22e6eb1e2173c99ba62922c998187e49784a8de4   # up, setup, prof base+cand, zl-w, ab.sh zl 10, collect, down
~/perf-valkey/kit/bin/verdict.py $(cat zl.files) --targets zinter2,zinterstore2,zunion2,zdiff2
~/perf-valkey/kit/bin/paired.py  $(cat zl.files) --targets zinter2,zinterstore2,zunion2,zdiff2
python3 diff_noalloc.py <base port> <cand port> <seed>
```

Spend: $3.91 actual (`vph cost`), worst case $6.48; rolling 24h worst case after: $262.55 of $1000.
