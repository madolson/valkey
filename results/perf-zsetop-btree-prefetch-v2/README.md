# zsetop-btree-prefetch-v2 (HYPOTHESES.md row 66)

Rows 53 (src[0] BTREE item prefetch in ZUNION/ZINTER/ZDIFF and the reply walk) and 59 (batched
ZINTER zuiFind) stacked on #280 (perf-zset-bulk-load).

- Base: `b9ad9bdd230ac971a63341571d069164f7300edb` (origin/perf-zset-bulk-load, #280 head)
- Cand: `e1a4324d16ec276e22e130d9099e4f19d4d9a42b` (base + cherry-picks of 1762699a6 and 99b7ee750, no conflicts)

## Interaction

None to resolve. The batch fills its 16 vals[] with zuiNext, and each zuiNext call keeps 16
src[0] items prefetched ahead (row 53). So the batch's hashtableFindBatch probes take members whose
items were already prefetched. No code was changed beyond the two cherry-picks.

## Pre-registration (written 2026-12-10 08:36 UTC, before the first round)

- Spec `pv-zs.yaml` (verbatim copy of results/perf-zset-bulk-load/), fill `fill_zr.py`.
- Targets: zinter2, zunion2, zunionstore2. Controls: smembers, zrange100.
- Run 1: one discarded warm-up round (bench zs-w, both variants), then **10 rounds** (zs-r1..r10),
  alternating order (ab.sh). No extension planned; one only by a HARNESS.md trigger.
- Decide with verdict.py and paired.py, `--targets zinter2,zunion2,zunionstore2`.
- Profiles (prof-base, prof-cand: zinter2, zunion2) run after the A/B rounds, never inside them.
- Layout replication (HARNESS.md, adopted 2026-12-10 08:40 UTC): if its trigger fires on run 1,
  run 2 on fresh hosts with `71ba11b32f8d2c8fe69fae9b3417ddd93e05340a` cherry-picked on top of
  both base and cand (pv-only branches `pv-zsbp2-pad-base`, `pv-zsbp2-pad-cand`, never in the PR),
  same spec, warm-up zr-w then 10 rounds zr-r1..r10, no profiles. Decision by run 2: WIN if every
  target is again a paired WIN (>= +2%, p < 0.01) and no workload is a LOSS by verdict.py or
  paired.py; otherwise LOSS. Final; no third run.
- Driver: `run.sh RUN BASESHA CANDSHA PREFIX PROF`.

## Result: WIN

Run `pv-zsbp2-1210-0837`, benches zs-w (discarded), zs-r1..zs-r10. Same hosts, alternating order.
The layout-replication trigger did not fire (no workload is a LOSS), so run 2 was not launched.

### verdict.py (`zs.verdict.md`)

| workload | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict |
|---|---|---|---|---|---|---|---|---|---|
| smembers | 10/10 | 21,349 | 21,552 | +0.95% | 0.684 | 0.012/0.009 | 3.075/3.051 | -0.8% | NEUTRAL |
| zinter2* | 10/10 | 15,066 | 18,754 | +24.48% | 0.000 | 0.006/0.005 | 3.667/3.015 | -17.8% | WIN |
| zrange100 | 10/10 | 92,430 | 93,009 | +0.63% | 0.165 | 0.012/0.008 | 0.927/0.911 | -1.7% | NEUTRAL |
| zunion2* | 10/10 | 3,514 | 3,859 | +9.83% | 0.000 | 0.007/0.003 | 14.703/13.435 | -8.6% | WIN |
| zunionstore2* | 10/10 | 3,984 | 4,474 | +12.30% | 0.000 | 0.003/0.006 | 13.135/11.699 | -10.9% | WIN |

VERDICT: WIN. drift: none.

### paired.py (`zs.paired.md`)

| workload | rounds | median ratio | cand>base | p (Wilcoxon) | verdict |
|---|---|---|---|---|---|
| smembers | 10 | +0.60% | 6/10 | 0.4922 | NEUTRAL |
| zinter2 (target) | 10 | +23.95% | 10/10 | 0.0020 | WIN |
| zrange100 | 10 | +0.68% | 7/10 | 0.3750 | NEUTRAL |
| zunion2 (target) | 10 | +9.65% | 10/10 | 0.0020 | WIN |
| zunionstore2 (target) | 10 | +12.38% | 10/10 | 0.0020 | WIN |

paired verdict: WIN. Largest control |delta| 0.68%, under half the smallest target delta (4.8%).

### Commands

```
results/perf-zsetop-btree-prefetch-v2/run.sh pv-zsbp2-1210-0837 b9ad9bdd230ac971a63341571d069164f7300edb e1a4324d16ec276e22e130d9099e4f19d4d9a42b zs 1
kit/bin/verdict.py $(cat zs.files) --targets zinter2,zunion2,zunionstore2
kit/bin/paired.py  $(cat zs.files) --targets zinter2,zunion2,zunionstore2
```

## Correctness

- `make`: no warnings. clang-format 18.1.8: no changes.
- `make -C src test-unit`: 993/993 passed.
- `./runtest --clients 4 --baseport 23600 --single unit/type/zset`: 389 ok, 0 err.
- `diffcheck.py` base vs cand (local builds of both SHAs): 300 rounds, 1200 comparisons, identical.
- `diff_zinter.py` base vs cand, seeds 1-3: 3 x 20,000 commands, 0 mismatches.

## Profiles (`perf/pv-zsbp2p-1210-1009/`)

Separate profile-only run `pv-zsbp2p-1210-1009` (fresh hosts, same SHAs), `prof-run.sh`: one
variant per bench, 120 s per workload, srvperf 30 s from 20 s in, one capture at a time. The
profiles in run 1 are invalid: my `run.sh` waited for the workloads out of spec order, so two
srvperf calls ran at once on the same `/tmp/pv.data`. The base pair came out identical and the cand
pair failed. Kept in `perf/broken-pv-zsbp2-1210-0837/` for the record only.

Share of main-thread samples (inclusive):

| frame | zinter2 base | zinter2 cand | zunion2 base | zunion2 cand |
|---|---|---|---|---|
| src[0] item read (`orderedIndexItemGetElement` under `zuiNext`) | 20.5% | 1.4% | 10.9% | 0.7% |
| `hashtableFind*` under `zuiFind*` | 37.9% | 44.2% | - | - |
| `zuiSdsFromValue` | 17.6% | 20.4% | 10.3% | 11.5% |
| `hashtableFindPositionForInsert` (ZUNION step 1) | - | - | 28.5% | 31.6% |
| `orderedIndexSortItems` (#280 step 2) | - | - | 10.5% | 11.2% |
| IPC (perf stat, 5 s) | 2.29 | 3.10 | 2.43 | 2.74 |

The src[0] item miss is gone in both. In cand zinter2 `hashtableIncrementalFindStep` is 25.0%
self: the batched probes still wait on the other zset's buckets. In cand zunion2 the largest
frames are step 1's insert probe (siphash 8.1% self, `findBucketForInsert` 5.2%) and the sort.
