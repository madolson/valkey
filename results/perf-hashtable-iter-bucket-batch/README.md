# hashtable-iter-bucket-batch (HYPOTHESES.md row 86)

## Pre-registration (written before the first round)

- Run `pv-hibb-1210-1614`, spec `pv-dt.yaml` here (docs/specs/pv-dt.yaml cut to sinter, sunion, smembers, lrange100, hgetall).
- Base `e0f56bca209b86899bb434ba7bdc18821fd050eb` (valkey-io/valkey), cand `dee25a07993ea601b4544651a41bc6b9ed014770` (madolson/valkey perf-hashtable-iter-bucket-batch).
- 1 discarded warm-up round (`dt-w`), then **10 rounds** (`dt-r1..r10`): expected win +3-15% (inferred) overlaps the ~5% MDE.
- Targets: sinter, sunion, smembers. Controls: lrange100, hgetall. hgetall was a brief target but the change does not touch hashes (`hashTypeNext` still calls `hashtableNext`), so it is a control.
- Decided by verdict.py and paired.py, plus HARNESS.md "Layout replication" if its trigger fires.
- Profiles after the A/B: base and cand, sinter/sunion/smembers, 60 s, perf 30 s from 20 s in.

## Verdict: LOSS

sinter, a target, lost 2.8% in 10/10 rounds (verdict.py p=0.000, paired p=0.002). smembers and sunion did not move enough to count. Layout replication does not apply because the loss is on a target, not only on controls. Final, no rerun.

The batch does remove the per-position iterator work. smembers `hashtableNext` self went from 23.6% to 9.3% + 6.2% `hashtableNextBatch`, and instructions retired dropped 4%. The saving reappears as `setTypeNext` self rising from 2.8% to 8.6%, which is `sdslen` on the returned element, and IPC fell from 3.14 to 3.02. Inferred, not measured: walking one position per call was spacing out element first-touches, which gave `prefetchBucketEntries` (issued for the next bucket) time to land. Handing out a whole bucket back to back reaches each element before its prefetch has arrived. sinter pays it again in `findKeyInBucketSSE2` (7.9% to 9.2%), the lookup in the other set that follows each element.

## A/B (run pv-hibb-1210-1614, dt-r1..r10; dt-w discarded)

verdict.py (`dt.verdict.md`):

| workload | base ops/s | cand ops/s | delta | p | CoV base/cand | verdict |
|---|---|---|---|---|---|---|
| sinter* | 22,107 | 21,493 | -2.78% | 0.000 | 0.008/0.008 | LOSS |
| sunion* | 3,206 | 3,227 | +0.63% | 0.000 | 0.005/0.004 | NEUTRAL |
| smembers* | 23,932 | 23,787 | -0.61% | 0.481 | 0.015/0.009 | NEUTRAL |
| lrange100 | 140,441 | 137,200 | -2.31% | 0.011 | 0.021/0.021 | NEUTRAL |
| hgetall | 21,456 | 21,105 | -1.63% | 0.052 | 0.010/0.016 | NEUTRAL |

paired.py (`dt.paired.md`): sinter -2.84% 0/10 p=0.0020 LOSS; sunion +0.69% 10/10 p=0.0020 (under +2%); smembers -0.39%; lrange100 -2.07% 1/10 p=0.027; hgetall -1.37%. The controls drifted -1.4 to -2.1% on untouched code, which is the known layout offset (HARNESS.md).

## Profiles (prof-base / prof-cand, 60 s, perf 30 s from 20 s; `perf/pv-hibb-1210-1614/`)

| workload | frame | base | cand |
|---|---|---|---|
| smembers | hashtableNext + NextBatch + setTypeNext | 23.6 + 0 + 2.8 | 9.3 + 6.2 + 8.6 |
| smembers | IPC | 3.14 | 3.02 |
| sinter | hashtableNext + NextBatch | 13.4 + 0 | 8.0 + 5.5 |
| sinter | findKeyInBucketSSE2 | 7.9 | 9.2 |
| sinter | IPC | 2.66 | 2.49 |
| sunion | hashtableNext + NextBatch | 7.9 + 0 | 4.8 + 3.6 |

Gate (before coding): `hashtableNext` samples on pv-rsh-1210-1401 cand smembers were spread over the per-position loop. The bucket-load `testb`/`je` pair accounted for 4.5 of 23.8 points, so the gate passed.

## Correctness

- `make`: no warnings.
- `make -C src test-unit` (GTEST_CFLAGS=-I/usr/local/include GTEST_LIBS="-L/usr/local/lib64 -lgtest -lgmock -lpthread"): 993/993, including new `next_batch_rehashing` (mid-rehash walk, partial batches mixed with hashtableNext) and `next_batch_safe_iterator_deletes`.
- `./runtest --clients 4 --baseport 23200` unit/type/set, hash, zset, unit/keyspace, unit/scan: 744 ok, 0 err.
- `--valgrind` unit/type/set, unit/type/hash: 224 ok, 0 err.
- Desktop quick check: `hashtableNextBatch` 7.7% self under SMEMBERS, so the path runs.

## Commands

`run.sh pv-hibb-1210-1614` (up, setup, dt-w, `ab.sh ... dt 10`, profiles, collect, down); `verdict.py $(cat dt.files) --targets sinter,sunion,smembers`; `paired.py` same. Spend: $3.45 actual (`vph cost`).
