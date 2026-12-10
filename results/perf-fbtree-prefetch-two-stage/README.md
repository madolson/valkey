# fbtree-prefetch-two-stage (HYPOTHESES.md row 87)

## Pre-registration (written before zl-w)

Base `bc64a9ba31ad9a871deca63020e342a371b4d21b` (#287 head, `perf-zuinext-partial-clear`), cand
`3f63fa8d5b80a8c8b9667bb0a04480d5f20d8945`. Plain builds. Spec `pv-zl.yaml` = #287's spec unchanged,
fill `fill_zr.py` unchanged. Targets zinter2, zunion2, zrange100; control smembers; zdiff2 and
zinterstore2 kept (also reach `fbtreePrefetchAhead`, judged as non-targets).

10 rounds (expected win a few percent, under the targets' MDE), one discarded warm-up round `zl-w`, no
extension, no second A/B. Decision by verdict.py and paired.py with HARNESS.md "Layout replication".
Profiles (base and cand: zinter2, zunion2, zrange100) after the A/B on the same hosts. A layout
replication, if triggered, runs only if it can be down by 20:40 UTC (credential cutoff); otherwise the
verdict is reported as LOSS by rule with the replication marked not run.

## Verdict

**WIN.** ZINTER 2 +3.04% (paired +2.72%, 10/10, p=0.002), ZUNION 2 +2.34% (paired +2.46%, 10/10,
p=0.002), ZINTERSTORE 2 +2.39% (paired +2.44%, 10/10). ZRANGE 0 99 is flat (+0.51%, paired +0.31%).
Control smembers paired +0.60%, under half the smallest target delta (1.23%). No LOSS, so Layout
replication does not apply. Run `pv-fbtps-1210-1612`.

## Change

`src/fbtree.c`: new `prefetchSlotLine()`, called once per item `fbtreePrefetchAhead()` prefetches. It
prefetches the `values[]` line for the item one item distance further ahead (32 with
`ZSET_RANGE_PREFETCH_DISTANCE` 16), without loading the slot. Within a leaf's last 8 slots it also
prefetches the adjacent leaf's header, so `num_items` is cached when either stage crosses into it.
Indices are bounded by `num_items`; a NULL adjacent leaf is never read.

## A/B

```
. ~/perf-valkey/kit/env.sh
~/perf-valkey/kit/bin/budget.sh 6.48
./run.sh pv-fbtps-1210-1612   # up, setup, zl-w, ab.sh 10 rounds, profiles, down
~/perf-valkey/kit/bin/verdict.py $(cat zl.files) --targets zinter2,zunion2,zrange100
~/perf-valkey/kit/bin/paired.py  $(cat zl.files) --targets zinter2,zunion2,zrange100
```

verdict.py (`zl.verdict.md`; c7i.4xlarge server, c7i.8xlarge loadgen, ami-024353d98924e8cab, kernel
6.18.65-133.194; drift: none):

| workload | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | verdict |
|---|---|---|---|---|---|---|---|
| zinter2* | 20,118 | 20,729 | +3.04% | 0.000 | 0.005/0.010 | 2.847/2.779 | WIN |
| zunion2* | 3,915 | 4,007 | +2.34% | 0.000 | 0.014/0.018 | 13.231/12.927 | WIN |
| zrange100* | 90,738 | 91,204 | +0.51% | 0.684 | 0.008/0.016 | 0.939/0.935 | NEUTRAL |
| zinterstore2 | 20,010 | 20,489 | +2.39% | 0.000 | 0.004/0.013 | 2.847/2.783 | WIN |
| zdiff2 | 5,540 | 5,484 | -1.02% | 0.190 | 0.009/0.022 | 9.307/9.383 | NEUTRAL |
| smembers | 20,258 | 20,536 | +1.37% | 0.315 | 0.013/0.019 | 3.183/3.111 | NEUTRAL |

paired.py (`zl.paired.md`):

| workload | median ratio | cand>base | p | verdict |
|---|---|---|---|---|
| zinter2 (target) | +2.72% | 10/10 | 0.0020 | WIN |
| zunion2 (target) | +2.46% | 10/10 | 0.0020 | WIN |
| zrange100 (target) | +0.31% | 6/10 | 0.4922 | NEUTRAL |
| zinterstore2 | +2.44% | 10/10 | 0.0020 | WIN |
| zdiff2 | -0.84% | 3/10 | 0.6250 | NEUTRAL |
| smembers | +0.60% | 7/10 | 0.2754 | NEUTRAL |

## Profiles (`perf/pv-fbtps-1210-1612/`, after the A/B, 60 s, perf 30 s from 20 s in)

| | zinter2 base/cand | zunion2 base/cand | zrange100 base/cand |
|---|---|---|---|
| fbtreePrefetchAhead self | 10.82% / 4.55% | 8.15% / 3.05% | 8.22% / 2.70% |
| siphash self | 9.86% / 10.09% | 8.83% / 9.27% | |
| memmove self | 8.10% / 8.12% | 5.41% / 6.17% | 23.33% / 24.69% |
| genericZrangebyrankCommand self | | | 6.78% / 7.59% |
| IPC (perf stat 5 s) | 2.41 / 2.56 | 2.62 / 2.72 | 1.45 / 1.54 |

The helper's self share falls by 5.5-6.3 points on all three, so the slot and leaf-header misses were
the cost. On ZINTER/ZUNION that turns into throughput. On ZRANGE 0 99 it does not: the samples move
to the reply copy and the command loop (inferred: the item miss now lands on first touch in
`orderedIndexItemGetElement`/memmove instead, and ZRANGE is bound by reply building and the kernel).

## Correctness

- `make`: no warnings. `make -C src test-unit` (GTEST by hand): 993/993 passed.
- `./runtest --clients 4 --baseport 23400 --single unit/type/zset`: 389 ok, 0 err; same under
  `--valgrind` (run twice): 389 ok, no valgrind errors.
- Differential, base `bc64a9ba3` vs cand local builds, seeds 1-3: `diff_noalloc.py` 3 x 20,000,
  `diff_zinter.py` 3 x 20,000, `diff_zrange.py` (new: ZRANGE/REV/BYSCORE/BYLEX/LIMIT/ZRANGESTORE
  on thinned BTREE zsets) 3 x 4,000: 0 mismatches (`diff_*.log`).

## Spend

`pv-fbtps-1210-1612`: $3.94 actual (worst case $6.48).
