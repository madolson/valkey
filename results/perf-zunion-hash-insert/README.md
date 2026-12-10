# zunion-hash-insert (HYPOTHESES.md row 64)

**VERDICT: WIN.** ZUNION 2 +12.0%, ZUNIONSTORE 2 +12.6% (10 rounds, 10/10 each, Mann-Whitney
p<0.001, paired p=0.002). Controls zinter2 +0.7%, smembers -0.3%, zrange100 -0.6%: flat.

Branch `perf-zunion-hash-insert`, stacked on `perf-zset-bulk-load` (#280).
Base `b9ad9bdd230ac971a63341571d069164f7300edb` (#280 head), cand
`40fda8d65bc7b01ba4a314b1cb0ecdd0e41edeec` (code commit; results are later commits).

Pre-registered before r1 (2026-12-10 08:24 UTC, commit "Pre-register zunion-hash-insert A/B"):
run `pv-zhi-1210-0824`, 10 rounds (expected win ~5-10%, near the zunion MDE), one discarded
warm-up round `zs-w`, no extension. Targets zunion2, zunionstore2; controls zinter2 (same
function, INTER branch, untouched), smembers, zrange100. Plain builds.

## Why

ZUNION step 1 (`t_zset.c:2236`) expanded the accumulating hashtable to the largest input only,
the union's lower bound. With mostly distinct members the table grows mid-loop and every insert
after that pays incremental rehash steps (re-hashing each moved entry with siphash). In the
#280 cand profile (pv-zsbl-1210-0540) `hashtableFindPositionForInsert` was 25.0% of the zunion2
main thread: rehash 8.7%, hashing the new key 4.6%, the rest bucket probing in a table that fits
in L2. Small cache-resident table, so prefetching the probes (brief option a) has little to hide;
the rehash was the lever. Fill: two random zsets share no members (union 1200 of 2 x 600).

## Change

Expand to the sum of the input sizes, the union's upper bound (`t_zset.c:2237-2241`). 5 lines.

Tradeoff (reviewer decision): with overlapping inputs the table is larger than needed and
ZUNIONSTORE keeps it. Desktop, 600-member zsets, `MEMORY USAGE` of the stored result:

| inputs | union | base B | cand B |
|---|---|---|---|
| 2 identical | 600 | 26,008 | 33,368 (+28%) |
| 2 half overlapping | 900 | 41,048 | 41,048 |
| 2 disjoint | 1200 | 50,008 | 50,008 |
| 4 identical | 600 | 26,008 | 49,688 (+91%) |

The hashtable shrinks only below 13% fill (`hashtable.c:95`), so 8+ identical inputs would shrink
on the next delete and fewer would not. ZUNION (reply only) frees the table at once.

## Profiles (EC2, `perf/pv-zhi-1210-0824/`, cand only, before the A/B)

Base profile is #280's cand at the same code (pv-zsbl-1210-0540, other hosts). Main thread:

| frame | zunion2 base | zunion2 cand | zunionstore2 base | zunionstore2 cand |
|---|---|---|---|---|
| hashtableFindPositionForInsert (incl.) | 25.04% | 17.62% | 28.70% | 19.90% |
| rehashStep* (anywhere) | 8.73% | 0.02% | 9.61% | 0.01% |
| hashKey under FindPositionForInsert | 4.64% | 5.62% | 5.72% | 6.43% |
| zuiNext (incl.) | 14.13% | 14.87% | 15.68% | 16.55% |

Top cand self symbols (zunion2): orderedIndexItemGetElement 13.7% (first touch of the source
BTREE item in zuiNext; row 66), siphash 6.1%, orderedIndexSortItems 5.7% (row 63), memmove 4.1%,
smp_call_function_many_cond 2.8% (TLB-shootdown IPIs, row 56). No new hypothesis: each remaining
item has a row.

## A/B

Spec `pv-zs.yaml`: unchanged copy of `results/perf-zset-bulk-load/pv-zs.yaml`; fill `fill_zr.py`
unchanged.

`kit/bin/verdict.py $(ls zs-r*.results.json | sort -V) --targets zunion2,zunionstore2` (`zs.verdict.md`):

| workload | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict |
|---|---|---|---|---|---|---|---|---|---|
| smembers | 10/10 | 21,135 | 21,072 | -0.30% | 0.971 | 0.012/0.010 | 3.091/3.095 | +0.1% | NEUTRAL |
| zinter2 | 10/10 | 16,129 | 16,237 | +0.67% | 0.143 | 0.009/0.006 | 3.451/3.423 | -0.8% | NEUTRAL |
| zrange100 | 10/10 | 113,447 | 112,716 | -0.64% | 0.247 | 0.019/0.009 | 0.783/0.795 | +1.5% | NEUTRAL |
| zunion2* | 10/10 | 3,440 | 3,853 | +12.00% | 0.000 | 0.004/0.004 | 14.779/13.443 | -9.0% | WIN |
| zunionstore2* | 10/10 | 3,911 | 4,405 | +12.65% | 0.000 | 0.008/0.008 | 13.203/11.943 | -9.5% | WIN |

VERDICT: WIN. drift: none.

`kit/bin/paired.py` (`zs.paired.md`): zunion2 +11.9%, zunionstore2 +12.8% (10/10, p=0.002);
smembers +0.2%, zinter2 +0.3%, zrange100 -0.8%. Every control's |delta| is below half the
target's. Paired verdict WIN.

## Correctness

- `make`: no warnings. clang-format 18.1.8: no changes.
- `./runtest --clients 4 --baseport 23200 --single unit/type/zset`: 389 ok, 0 err.
- `diffcheck.py` (copied from #280): base vs cand servers on the desktop, 300 random rounds,
  1200 comparisons of ZUNION/ZINTER WITHSCORES, ZUNIONSTORE/ZINTERSTORE + ZRANGE, ZRANK, later
  ZADD/ZREM and OBJECT ENCODING: all identical.
- No hashtable.c change, so no `test-unit`.

Spend: $3.21 actual (`vph cost`), worst case $6.48; rolling 24h worst case after: $250.84 of $1000.

## Commands

```bash
RUN=pv-zhi-1210-0824
./run.sh $RUN 40fda8d65bc7b01ba4a314b1cb0ecdd0e41edeec   # up, setup, prof cand, zs-w, ab.sh zs 10, collect, down
~/perf-valkey/kit/bin/verdict.py $(ls zs-r*.results.json | sort -V) --targets zunion2,zunionstore2
~/perf-valkey/kit/bin/paired.py  $(ls zs-r*.results.json | sort -V) --targets zunion2,zunionstore2
python3 diffcheck.py <base port> <cand port> 300
```
