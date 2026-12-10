# zset-load-order-check-score (HYPOTHESES.md row 76)

**VERDICT: NEUTRAL.** The integer score compare removes the order check's memcmp from the profile
(17.5% of samples to 1.4% on restore), but the time moves to `siphash` in the next step,
`hashtableAdd`, which is the next code to read the freshly written item. RESTORE throughput:
restore +1.11% (p=0.105; paired +2.20%, 7/10, p=0.084), restore-ties -1.04% (p=0.247), controls
smembers +1.58%, zrange100 -0.58%. Run `pv-zlocs-1210-1159`, 10 rounds.

Branch `perf-zset-load-order-check-score`, base `c1c70c939d2eea9b99aa6416cacf3813bc3839f7`
(#285 head), cand `98a3793c134810f3f3d61c037482cbba9b232c1c` (code and unit test; this README is a
later commit).

## Pre-registration (written before vph up)

Change: `orderedIndexItemCompare` (`src/ordered_index.c`) compares the 8-byte big-endian score
prefix as a uint64 and calls `sdscmp` only on equal scores. Its only caller is the RDB/RESTORE
zset order check in `rdbLoadObject` (`src/rdb.c:2401`).

Base `c1c70c939d2eea9b99aa6416cacf3813bc3839f7` (#285 head, origin/perf-zset-bulk-load-other-paths),
cand `98a3793c134810f3f3d61c037482cbba9b232c1c` (branch perf-zset-load-order-check-score), both
from madolson/valkey.

Run `pv-zlocs-1210-1159`, spec `pv-zl.yaml` (copy of row 65's, zadd dropped, restore-ties added), fill
`fill_zr.py` (row 65's plus 5000 zsets `t:<12d>` x 600 members, every score 0). Workloads per
variant per round: restore (target, 10000 zsets x 600 distinct scores), restore-ties (target and
no-harm check, all-equal scores: the sdscmp path), zrange100 (control), smembers (control).

Expected win ~3-8% on restore (the order check is 15.2% of main thread in pv-zblop-1210-1022's cand
profile, inferred: most of it goes away if the memcmp cost is real and not skid). Under the
restore MDE for the small end, so **10 rounds**, one discarded warm-up round `zl-w`, no extension.
Profiles first (60 s per workload, base and cand, perf 30 s from 25 s in) to show the integer
compare runs; the A/B starts after that check. Verdict: `verdict.py` and `paired.py` with
`--targets restore,restore-ties` on the 10 round files, plus HARNESS.md "Layout replication".

## Profiles (`perf/pv-zlocs-1210-1159/`, 60 s bench per variant, perf 30 s from 25 s in, before the A/B)

Share of valkey-server samples (all threads; bio_lazy_free included in the denominator):

| frame | base restore | cand restore | base restore-ties | cand restore-ties |
|---|---|---|---|---|
| rdbLoadObject | 87.08% | 87.25% | 86.84% | 87.58% |
| order check (leafCmpByValue / orderedIndexItemCompare / sdscmp) | 17.46% | 1.40% | 18.89% | 1.06% + sdscmp tail call* |
| hashtableAdd | 16.96% | 33.28% | 17.08% | 15.30% |
| orderedIndexItemCreate | 26.96% | 26.87% | 25.24% | 24.18% |

\* cand restore-ties: `orderedIndexItemCompare` tail-calls `sdscmp`, which shows as a direct child of
rdbLoadObject (22.7% of rdbLoadObject samples), so the sdscmp path runs on ties as intended.

Within cand restore's hashtableAdd, `siphash` went from 2.95e9 to 18.4e9 sampled cycles
(`hashtableAddOrFind;hashKey;siphash`), the same size as the memcmp that left. The cost is not the
compare: it is the first read of a just-allocated, just-written item (cold line or store
forwarding, inferred, not measured; perf stat cache events read 0 on c7i). Whoever reads the item
first pays it. perf stat over 5 s: IPC 1.86 base, 1.77 cand.

Profile benches (perf attached, 1 trial, not decision numbers): restore 8,028 / 7,974, restore-ties
8,257 / 7,804 base/cand.

## A/B

`kit/bin/verdict.py $(ls zl-r*.results.json | sort -V) --targets restore,restore-ties` (`zl.verdict.md`):

| workload | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict |
|---|---|---|---|---|---|---|---|---|---|
| restore* | 10/10 | 8,638 | 8,734 | +1.11% | 0.105 | 0.017/0.027 | 0.561/0.546 | -2.6% | NEUTRAL |
| restore-ties* | 10/10 | 8,423 | 8,335 | -1.04% | 0.247 | 0.034/0.025 | 0.576/0.580 | +0.7% | NEUTRAL |
| smembers | 10/10 | 20,426 | 20,748 | +1.58% | 0.000 | 0.007/0.008 | 3.175/3.139 | -1.1% | NEUTRAL |
| zrange100 | 10/10 | 104,518 | 103,916 | -0.58% | 0.971 | 0.013/0.018 | 0.843/0.851 | +0.9% | NEUTRAL |

VERDICT: NEUTRAL, drift none. Hosts c7i.4xlarge server, c7i.8xlarge loadgen, Xeon 8488C, kernel
6.18.65-133.194.amzn2023, ami-024353d98924e8cab.

`kit/bin/paired.py` (`zl.paired.md`): restore +2.20% (7/10, p=0.084), restore-ties -1.25% (4/10,
p=0.19), smembers +1.52% (9/10, p=0.0059), zrange100 -0.14%. Paired NEUTRAL. The restore paired
delta is within 1.5x of the untouched smembers control (+1.52%), the layout floor (row 57).
Layout replication does not apply (no LOSS). Warm-up `zl-w` (discarded): restore 8,622 / 8,696,
restore-ties 8,608 / 8,311.

## Commands

```bash
results/perf-zset-load-order-check-score/run.sh pv-zlocs-1210-1159 98a3793c134810f3f3d61c037482cbba9b232c1c
echo 10 > results/perf-zset-load-order-check-score/go   # after the profile check
kit/bin/verdict.py $(ls zl-r*.results.json | sort -V) --targets restore,restore-ties
kit/bin/paired.py $(ls zl-r*.results.json | sort -V) --targets restore,restore-ties
```

Cost $2.96 (`vph cost`).

## Correctness

- `make`: no warnings. clang-format 18.1.8 on touched files.
- `make -C src test-unit` (gtest from /tmp/vb-open-loop-scripts/gtest, passed with `-isystem`: with
  `-I`, `-Werror=float-equal` fires inside gtest.h on base's existing test too): 994/994 passed.
  New `OrderedIndexTest.ItemCompareMatchesSdscmp`: 200,000 random pairs (ties, +/-inf, -0 vs 0,
  +/-1e-300, +/-1e300, random doubles; empty, NUL, 0xff and prefix elements) must give the sign of
  `sdscmp` on the packed items and be antisymmetric. It fails with the byte swap removed
  (`x < y` on the raw big-endian words).
- `./runtest --clients 4 --baseport 23400 --single unit/type/zset --single unit/dump --single
  integration/rdb --single integration/corrupt-dump`: 583 ok, 0 failed (`tcl.log`).
- `saveload_check.sh` (desktop): 300 random zsets (5 to 5000 members; -inf, +inf, 0, -0, 1e300,
  -1e-300, small integers, random floats) written and saved by base, loaded by base and by cand:
  ZRANGE WITHSCORES, ZRANK and ZSCORE of every member identical to the pre-save dump (md5
  a5a8fda56c49ddbbb38b96b5384d32fb, 2,948,500 lines, all three).

## New hypothesis

- zset-load-first-touch: on RESTORE of BTREE zsets, ~17% of samples sit on the first read of each
  new packed item (memcmp in base, siphash in cand). Hashing the element from the loaded `sdsele`
  (still hot, before `orderedIndexItemCreate` copies it) would not help, since the stall is on the
  new item. Prefetch-for-write of the next item's allocation, or allocating items in batches from
  contiguous memory, could. Inferred; the RESTORE REPLACE benchmark frees the old zset on the bio
  thread, so the main thread allocates from memory last touched by another core, which may
  overstate what a startup RDB load sees. Check on a real `DEBUG RELOAD` profile before testing.
