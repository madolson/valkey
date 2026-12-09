# perf-setop-batch-lookup: LOSS

Batching SINTER/SDIFF member lookups with `hashtableFindBatch` is slower on every target. The
existing primitive (v1, round-robin `hashtableIncrementalFindStep`) costs SINTER 17.7%. A tighter
batch (v2, hash and prefetch every bucket, then plain `findBucket`) still costs 4.7%. The serial
loop already runs at IPC 2.4-2.6: the out-of-order core overlaps the misses, and batching only adds work.

- Base: upstream/unstable `c436cab4af62d73be3b8ff4ddf8e13ca08a65788`.
- v1 (`cand`): `7a973a5a3`, `src/t_set.c` only. When every input set is hashtable-encoded, pull 16
  members of `sets[0]`, `hashtableFindBatch` them in `sets[1]`, then the undecided ones in `sets[2]`...,
  emit in iteration order. SINTERCARD LIMIT and the same-set shortcut kept.
- v2 (`cand2`): `1c295548c` = v1 plus `hashtableFindBatch` rewritten as hash + bucket prefetch for all
  keys, then `findBucket` per key (`src/hashtable.c`).
- Per-slot ring variant (brief's second option) not measured. It drives the same
  `hashtableIncrementalFindStep` state machine that makes v1 lose (inferred, not measured).

## A/B (EC2, valkey-benchmark, 5 alternating rounds, run `pv-setop-1209-0610`)

c7i.4xlarge server / c7i.8xlarge loadgen, us-west-2a, no host drift. Targets marked `*`.

### v1 vs base
| workload | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|
| hset | 5/5 | 202,374 | 203,804 | +0.71% | 1.000 | 0.025/0.016 | 0.455/0.439 | -3.5% | NEUTRAL |  |
| lrange100 | 5/5 | 145,159 | 142,633 | -1.74% | 0.548 | 0.026/0.018 | 0.607/0.583 | -4.0% | NEUTRAL |  |
| sdiff* | 5/5 | 5,753 | 5,568 | -3.21% | 0.008 | 0.010/0.006 | 8.879/9.143 | +3.0% | LOSS | tput -3.2%, p=0.008  |
| sinter* | 5/5 | 22,421 | 18,453 | -17.70% | 0.008 | 0.013/0.010 | 2.567/3.007 | +17.1% | LOSS | tput -17.7% <= -5.0%  |
| sinter3* | 5/5 | 21,714 | 17,745 | -18.28% | 0.008 | 0.025/0.014 | 2.655/3.151 | +18.7% | LOSS | tput -18.3% <= -5.0%  |
| sintercard* | 5/5 | 22,872 | 19,002 | -16.92% | 0.008 | 0.017/0.011 | 2.519/2.935 | +16.5% | LOSS | tput -16.9% <= -5.0%  |
| smembers | 5/5 | 24,016 | 24,408 | +1.63% | 0.151 | 0.016/0.008 | 2.775/2.727 | -1.7% | NEUTRAL |  |

VERDICT: LOSS (targets: sdiff, sinter, sinter3, sintercard)

### v2 vs base
| workload | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|
| hset | 5/5 | 202,374 | 200,920 | -0.72% | 0.690 | 0.025/0.017 | 0.455/0.455 | +0.0% | NEUTRAL |  |
| lrange100 | 5/5 | 145,159 | 139,980 | -3.57% | 0.548 | 0.026/0.016 | 0.607/0.615 | +1.3% | NEUTRAL |  |
| sdiff* | 5/5 | 5,753 | 5,717 | -0.63% | 0.690 | 0.010/0.002 | 8.879/8.927 | +0.5% | NEUTRAL |  |
| sinter* | 5/5 | 22,421 | 21,359 | -4.74% | 0.008 | 0.013/0.012 | 2.567/2.647 | +3.1% | LOSS | tput -4.7%, p=0.008  |
| sinter3* | 5/5 | 21,714 | 20,937 | -3.58% | 0.008 | 0.025/0.013 | 2.655/2.719 | +2.4% | LOSS | tput -3.6%, p=0.008  |
| sintercard* | 5/5 | 22,872 | 22,234 | -2.79% | 0.016 | 0.017/0.009 | 2.519/2.551 | +1.3% | NEUTRAL |  |
| smembers | 5/5 | 24,016 | 23,520 | -2.07% | 0.016 | 0.016/0.008 | 2.775/2.823 | +1.7% | NEUTRAL |  |

VERDICT: LOSS (targets: sdiff, sinter, sinter3, sintercard)

### v2 vs v1 (same caller, only `hashtableFindBatch` differs)
| workload | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|
| hset | 5/5 | 203,804 | 200,920 | -1.41% | 0.690 | 0.016/0.017 | 0.439/0.455 | +3.6% | NEUTRAL |  |
| lrange100 | 5/5 | 142,633 | 139,980 | -1.86% | 0.222 | 0.018/0.016 | 0.583/0.615 | +5.5% | NEUTRAL |  |
| sdiff* | 5/5 | 5,568 | 5,717 | +2.67% | 0.008 | 0.006/0.002 | 9.143/8.927 | -2.4% | WIN | tput +2.7%, p=0.008  |
| sinter* | 5/5 | 18,453 | 21,359 | +15.75% | 0.008 | 0.010/0.012 | 3.007/2.647 | -12.0% | WIN | tput +15.7%, p=0.008  |
| sinter3* | 5/5 | 17,745 | 20,937 | +17.99% | 0.008 | 0.014/0.013 | 3.151/2.719 | -13.7% | WIN | tput +18.0%, p=0.008  |
| sintercard* | 5/5 | 19,002 | 22,234 | +17.01% | 0.008 | 0.011/0.009 | 2.935/2.551 | -13.1% | WIN | tput +17.0%, p=0.008  |
| smembers | 5/5 | 24,408 | 23,520 | -3.64% | 0.008 | 0.008/0.008 | 2.727/2.823 | +3.5% | LOSS | tput -3.6%, p=0.008  |

smembers, lrange100, hset do not run changed code. Their spread (up to -3.6% at p=0.008 in v2 vs v1)
is the A/A noise BASELINE.md warns about.

## Desktop quick check (AMD EPYC 9R14, labeled quick, not a decision)

perf stat over 100k SINTER of 2 x 1000-member sets: base 188k user cycles and 452k instructions per
request (IPC 2.4), v2 190k cycles and 444k instructions. perf on v1: `hashtableIncrementalFindStep`
31.6% + `hashtableFindBatch` 10.0% self, against `findBucket` 22.5% on base.

## Commands

```
vph up docs/specs/pv-dt-setop.yaml --run-id pv-setop-1209-0610   # via run-ab3.sh
vph setup ... base.ref=c436cab4 cand=madolson/valkey 7a973a5a3 cand2=madolson/valkey 1c295548c
vph run ... --bench-id ab-r1..5, odd rounds [base,cand,cand2], even [cand2,cand,base]
kit/bin/verdict.py ab-r{1..5}.results.json --targets sinter,sinter3,sintercard,sdiff [--cand cand2] [--base cand]
```
Spec `pv-dt-setop.yaml`: pv-dt fill, workloads sinter, sinter3, sintercard, sdiff, smembers,
lrange100, hset. Driver `run-ab3.sh`. Raw `ab-r*.results.json` and `*.verdict.md` in this directory.

## Correctness

- `make`: no warnings.
- `./runtest --single unit/type/set` (v1): 122 passed. v2: `unit/type/set`, `unit/type/hash`,
  `unit/type/zset`: 615 passed, 0 failed.
- `make -C src test-unit` (v2, gtest from /usr/local): all 990 passed.
- Differential vs a base build, 766 random SINTER/SDIFF/SINTERCARD [LIMIT]/SINTERSTORE/SDIFFSTORE
  commands over intset, listpack and hashtable sets (missing and repeated keys included), replies
  compared sorted: 0 mismatches, v1 and v2.
