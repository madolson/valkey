# zset-sort-short-runs (HYPOTHESES.md row 63)

**VERDICT: LOSS** (by rule, on a control). Control smembers -3.69% (10 rounds, p=0.001; paired
-3.73%, 1/10, p=0.0039). The change cannot reach SMEMBERS, and zunion2u, where it is a no-op (every
equal-score run has length 1), reads -2.94% (p=0.023): the same layout offset seen on smembers in
#280's own A/B (-3.3%) and pv-zsbp-1210-0229 (-2.6%). The targets moved +2.09% zunion2 and +2.37%
zunionstore2 (p=0.023/0.015; paired +3.05%/+2.50%, p=0.065/0.037), not significant and no larger
than the offset. The insertion sort removes qsort from the profile (5.9-6.8% to 0.2-0.4%), but
the ~3% it saves cannot be separated from code-layout noise between two builds.

Pre-registered before r1 (2026-12-10 08:10 UTC): 10 rounds (expected win near the floor), one
discarded warm-up round `zs-w`, run `pv-zssr-1210-0807`. Targets zunion2, zunionstore2 (tied
scores), zunion2u (no ties, no-harm check); controls smembers, zrange100. No extension. Plain builds.

Base `85b8e4aac71ebbd6faa0813fd22b3f287ab9995c` (`perf-zset-bulk-load` code commit, #280), cand
`0ac875349c33904e5f8b0f7ac26503eda3855961`.

## Change

`orderedIndexSortItems` (`src/ordered_index.c`): equal-score runs under 16 items get an insertion
sort with `sdscmp` (scores are equal inside a run); runs of 16 or more still use qsort.

## Profiles (EC2, `perf/pv-zssr-1210-0807/`)

Bench `prof-base`/`prof-cand`, 60 s, perf 30 s from 20 s in, before the A/B. Main-thread inclusive:

| frame | zunion2 base | zunion2 cand | zunionstore2 base | zunionstore2 cand |
|---|---|---|---|---|
| orderedIndexSortItems | 10.86% | 8.16% | 12.08% | 9.04% |
| of which qsort | 5.86% | 0.24% | 6.81% | 0.35% |
| sdscmp under the sort | 1.90% | 1.47% | 2.20% | 1.78% |
| IPC (perf stat) | 2.41 | 2.42 | 2.39 | 2.38 |

The path runs. What is left of the sort is its own body (6.4% self in cand zunion2: the 8x256
histogram build and radix passes, inferred from the absence of callees).

## A/B

Spec `pv-zs.yaml`: #280's `pv-zs.yaml` minus zinter2 (no sort on the INTER path), plus zunion2u.
Fill `fill_zs.py`: #280's `fill_zr.py` plus 10000 `u:` zsets x 600 with score
`rank * 10000 + zset index`, so no score repeats across zsets.

`kit/bin/verdict.py $(ls zs-r*.results.json | sort -V) --targets zunion2,zunionstore2,zunion2u` (`zs.verdict.md`):

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 21,713 | 20,913 | -3.69% | 0.001 | 0.029/0.016 | 3.039/3.147 | +3.6% | LOSS | tput -3.7%, p=0.001 |
| zrange100 | ZRANGE z:__rand_int__ 0 99 | 10/10 | 103,539 | 101,801 | -1.68% | 0.529 | 0.056/0.051 | 0.855/0.863 | +0.9% | NEUTRAL | |tput| < 2.0% or p=0.529 >= 0.01 |
| zunion2* | ZUNION 2 z:__rand_int__ z:__rand_int__ | 10/10 | 3,583 | 3,658 | +2.09% | 0.023 | 0.031/0.029 | 14.379/14.047 | -2.3% | NEUTRAL | |tput| < 2.0% or p=0.023 >= 0.01 |
| zunion2u* | ZUNION 2 u:__rand_int__ u:__rand_int__ | 10/10 | 3,792 | 3,680 | -2.94% | 0.023 | 0.021/0.016 | 13.579/13.959 | +2.8% | NEUTRAL | |tput| < 2.0% or p=0.023 >= 0.01 |
| zunionstore2* | ZUNIONSTORE zdst 2 z:__rand_int__ z:__ra | 10/10 | 4,058 | 4,154 | +2.37% | 0.015 | 0.021/0.021 | 12.823/12.555 | -2.1% | NEUTRAL | |tput| < 2.0% or p=0.015 >= 0.01 |

VERDICT: LOSS (targets: zunion2, zunion2u, zunionstore2)
drift: none.

`kit/bin/paired.py` (`zs.paired.md`):

| workload | rounds | median ratio | cand>base | p (Wilcoxon) | verdict |
|---|---|---|---|---|---|
| smembers | 10 | -3.73% | 1/10 | 0.0039 | LOSS |
| zrange100 | 10 | +1.45% | 6/10 | 0.8457 | NEUTRAL |
| zunion2 (target) | 10 | +3.05% | 8/10 | 0.0645 | NEUTRAL |
| zunion2u (target) | 10 | -1.87% | 2/10 | 0.0098 | NEUTRAL |
| zunionstore2 (target) | 10 | +2.50% | 9/10 | 0.0371 | NEUTRAL |

paired verdict: LOSS

## Correctness

- `make`: no warnings. clang-format 18.1.8 applied.
- `make -C src test-unit`: 994/994 passed, including new `OrderedIndexTest.SortShortAndLongTiedRuns`
  (20 rounds of 50 runs with lengths 1, 2, 3, 7, 15, 16, 17, 40, 200, shuffled, checked against
  `std::sort`, then bulk-loaded and validated). Reversing the insertion sort comparison fails it
  and `SortAndBulkLoadMatchesInsert`.
- `./runtest --clients 4 --baseport 23000 --single unit/type/zset`: 389 ok, 0 err.
- `diffcheck.py` (#280's, plus a mode with integer scores from a small span so tied runs are 1-20
  items): base vs cand on the desktop, 300 rounds, 1200 comparisons, all identical.

## Commands

```bash
RUN=pv-zssr-1210-0807
./run.sh $RUN 0ac875349c33904e5f8b0f7ac26503eda3855961   # up, setup, prof base, prof cand, zs-w, ab.sh zs 10, collect, down
~/perf-valkey/kit/bin/verdict.py $(ls zs-r*.results.json | sort -V) --targets zunion2,zunionstore2,zunion2u
~/perf-valkey/kit/bin/paired.py  $(ls zs-r*.results.json | sort -V) --targets zunion2,zunionstore2,zunion2u
python3 diffcheck.py <base port> <cand port> 300
```

Spend: $3.44 actual (`vph cost`), worst case $6.48.
