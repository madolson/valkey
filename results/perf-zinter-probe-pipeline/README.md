# zinter-probe-pipeline (HYPOTHESES.md row 74)

Pipeline the ZINTER lookups into src[1]: hash and prefetch batch k+1's buckets before resolving
batch k. Stacked on #283 (perf-zsetop-btree-prefetch-v2).

- Base: `1e1c39446b31d43099dd5817887fd133ffab970c` (origin/perf-zsetop-btree-prefetch-v2, #283 head)
- Cand: `7c8fcbd49f1e375fbfc6736ca66d207b1fe4b242` (perf-zinter-probe-pipeline): pipelined src[1] lookups, batch 16
- Candb: `2705daf376918d92856d274ee6d9974416cf8c32` (perf-zinter-probe-pipeline-b32): base with ZINTER_FIND_BATCH_SIZE 32, the cheaper check from the brief

## Pre-registration (written 2026-12-10 10:49 UTC, before vph up)

- Run `pv-zpp-1210-1049`, spec `pv-zpp.yaml` (pv-zs.yaml from #283's results, workloads cut), fill `fill_zr.py` (unchanged).
- Targets: zinter2, zinter3, zintercard2. Controls: smembers, zrange100.
- One discarded warm-up round (zpp-w, all three variants), then **10 rounds** (zpp-r1..r10), each
  round all three variants in a balanced rotation of six orders (run.sh). 10 because the expected
  win (~5-10% on zinter2, inferred: one bucket-miss wait per 16-member batch out of ~38 batches per
  command) may be under MDE once layout noise is counted. No extension planned.
- Decide cand vs base and candb vs base separately, each with verdict.py and paired.py
  (`--targets zinter2,zinter3,zintercard2`), HARNESS.md rules including Layout replication.
  cand is the hypothesis; candb is a secondary check. If both win, the one with the larger
  paired zinter2 delta goes forward; the other is reported only.
- Profiles (prof-base, prof-cand, prof-candb; zinter2, 60 s, srvperf 30 s from 20 s in) after the
  A/B rounds, one at a time.
- Driver: `run.sh pv-zpp-1210-1049`.
- Workload note: the fill draws a random 10-digit suffix per member, so two random zsets share
  ~0 members. Every lookup is a miss in src[1], mask goes to 0 after src[1], and zinter3 never
  reaches src[2]. The targets measure the src[1] probe path, which is what cand changes.

## Result: LOSS

Run `pv-zpp-1210-1049`. Bench zpp-w was the discarded warm-up, then zpp-r1..zpp-r10, all three variants on the same hosts in rotated order. No extension was made. The layout-replication trigger did not fire: cand loses on its own targets.

### cand (pipelined probes) vs base: LOSS (`cand.verdict.md`, `cand.paired.md`)

| workload | base ops/s | cand ops/s | delta | p (MW) | CoV base/cand | paired median | cand>base | p (Wilcoxon) | verdict / paired |
|---|---|---|---|---|---|---|---|---|---|
| zinter2* | 19,597 | 18,665 | -4.76% | 0.000 | 0.010/0.014 | -5.04% | 0/10 | 0.0020 | LOSS / LOSS |
| zinter3* | 19,516 | 18,452 | -5.45% | 0.000 | 0.018/0.015 | -4.69% | 0/10 | 0.0020 | LOSS / LOSS |
| zintercard2* | 19,667 | 18,759 | -4.61% | 0.000 | 0.018/0.016 | -4.47% | 0/10 | 0.0020 | LOSS / LOSS |
| smembers | 22,476 | 22,579 | +0.46% | 0.912 | 0.032/0.017 | -0.49% | 4/10 | 0.8457 | NEUTRAL / NEUTRAL |
| zrange100 | 94,949 | 94,129 | -0.86% | 0.739 | 0.025/0.021 | -0.31% | 5/10 | 0.9219 | NEUTRAL / NEUTRAL |

### candb (batch 32) vs base: NEUTRAL (`candb.verdict.md`, `candb.paired.md`)

| workload | base ops/s | candb ops/s | delta | p (MW) | paired median | candb>base | p (Wilcoxon) | verdict / paired |
|---|---|---|---|---|---|---|---|---|
| zinter2* | 19,597 | 20,045 | +2.29% | 0.075 | +2.08% | 8/10 | 0.1055 | NEUTRAL / NEUTRAL |
| zinter3* | 19,516 | 19,908 | +2.01% | 0.015 | +2.03% | 10/10 | 0.0020 | NEUTRAL / WIN |
| zintercard2* | 19,667 | 20,107 | +2.24% | 0.043 | +2.63% | 8/10 | 0.0098 | NEUTRAL / WIN |
| smembers | 22,476 | 23,365 | +3.96% | 0.043 | +3.32% | 10/10 | 0.0020 | NEUTRAL / WIN |
| zrange100 | 94,949 | 94,614 | -0.35% | 0.684 | +0.13% | 5/10 | 0.8457 | NEUTRAL / NEUTRAL |

Paired WIN does not apply. smembers cannot reach the change, yet it moved +3.32% (10/10), more than the targets did. That fails the control rule (|control| < half the target delta). The target gain is at the layout floor, so candb stays NEUTRAL. cand vs candb: cand is -6.4% to -6.9% on every target (`cand-vs-candb.*.md`).

### Why the pipeline lost (profiles `perf/pv-zpp-1210-1049/`, zinter2, 30 s)

| | base | cand | candb |
|---|---|---|---|
| ops/s (profile bench) | 19,528 | 18,563 | 20,013 |
| IPC | 2.80 | 2.76 | 2.86 |
| instructions / op (M) | 0.521 | 0.539 | 0.519 |
| cycles / op (M) | 0.186 | 0.196 | 0.181 |
| `hashtableIncrementalFindStep` self | 24.4% | 24.9% | 25.4% |
| `siphash` self | 8.6% | 13.4% | 8.8% |

The premise does not hold on this keyspace. At IPC 2.8 the probe is not waiting on memory, and the Step self share stays the same when the buckets are prefetched one batch early. Inferred, not measured: the src[1] tables (~100 buckets x 64 B per zset, 10,000 zsets, ~60 MB) fit in the 105 MB L3, so a bucket probe is an L3 hit, not a DRAM miss. The pipeline adds +3.5% instructions per op (a second pass over the states, the double buffer, and pausing and resuming rehash). siphash self rose by 4.8 points. Its only caller is `hashtableIncrementalFindInit` (`prof_callers.py`), which now runs right after the member copy and the bucket prefetch. Why it costs more is inferred, not measured.

### Commands

```
results/perf-zinter-probe-pipeline/run.sh pv-zpp-1210-1049
kit/bin/verdict.py $(cat zpp.files) --base base --cand cand  --targets zinter2,zinter3,zintercard2
kit/bin/paired.py  $(cat zpp.files) --base base --cand cand  --targets zinter2,zinter3,zintercard2
kit/bin/verdict.py $(cat zpp.files) --base base --cand candb --targets zinter2,zinter3,zintercard2
kit/bin/paired.py  $(cat zpp.files) --base base --cand candb --targets zinter2,zinter3,zintercard2
```

## Correctness

- `make`: no warnings for cand or candb. clang-format 18.1.8 applied to `src/t_zset.c`.
- `make -C src test-unit`: not run, because `hashtable.c` is unchanged (the existing incremental find API is used).
- `./runtest --clients 4 --baseport 23200 --single unit/type/zset` (cand) and `--baseport 23280` (candb): 389 ok, 0 err each (`zset-test-cand.log`, `zset-test-candb.log`).
- `diff_zinter.py` base vs cand and base vs candb, seeds 1-3: 3 x 20,000 commands, 0 mismatches each.
- `rehash_check.py` base vs cand and base vs candb: 300 MULTI transactions that grow src[1] one member per ZADD, then run ZINTER, ZINTER with src[1] repeated, ZINTERCARD LIMIT and ZINTERSTORE. 53 of them ran while src[1] was mid-rehash. 0 mismatches.
- Fast path shown before the A/B (desktop, quick check only, `desktop-fastpath-check.txt`): `zuiFindBatchStart` is 40.6% inclusive under ZINTER.
