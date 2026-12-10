# iter-batch-prefetch-distance (HYPOTHESES.md row 90)

## Pre-registration (written before the first round)

- Run `pv-ibpd-1210-1757`, spec `pv-dt.yaml` here (docs/specs/pv-dt.yaml cut to sinter, sunion, smembers, lrange100, hgetall; ttl 2.5 h).
- Base `e0f56bca209b86899bb434ba7bdc18821fd050eb` (valkey-io/valkey unstable), cand `4254145ab97db0e2c70dd0e1656840b326f8efac` (madolson/valkey perf-iter-batch-prefetch-distance: row 86's batch plus prefetch distance 2 in the batch path).
- 1 discarded warm-up round (`dt-w`), then **10 rounds** (`dt-r1..r10`): expected effect is small (recover row 86's -2.8% sinter plus at most a few %), under the ~5% MDE. Credentials end 20:56 UTC, so `run.sh` starts no round after 20:15 UTC; if that cuts the A/B below 10, the verdict uses the rounds that ran (at least 5, else INCONCLUSIVE).
- Targets: sinter, sunion, smembers. Controls: lrange100, hgetall (hashes do not use the batch path).
- Decided by verdict.py and paired.py, plus HARNESS.md "Layout replication" if its trigger fires.
- Gate (brief): cand smembers `setTypeNext` self share must fall from row 86's 8.6% toward base ~3%. Checked on the desktop in parallel with EC2 setup; the run is torn down if it fails.
- Profiles after the A/B: cand then base, sinter/sunion/smembers, 60 s, perf 30 s from 20 s in.

## Verdict: LOSS

paired.py gives LOSS on the control lrange100: median ratio -5.35% (3/10 rounds above base, p=0.049), which crosses the -5% rule. verdict.py gives NEUTRAL everywhere (CoV 1.2-4.6%, a noisier run than row 86's). Layout replication does not apply because no target is a paired WIN. Final, no rerun.

The hypothesis itself fails its gate, whatever is behind the control. On EC2, cand smembers `setTypeNext` self is 8.6%, the same as row 86's cand (8.6%) and still well above base (3.1%). IPC is 3.06 against base 3.20 (row 86: 3.02 against 3.14). So prefetching one bucket further ahead did not remove the stall, and the stall is probably not a late prefetch (inferred). `sdslen` is its own frame here at 4.8% base and 4.9% cand, so the extra `setTypeNext` self time is the batch buffer handling, not the element's first touch (inferred, not annotated). sinter: -2.35% (p=0.14), against row 86's -2.78%. Both are inside this run's noise, so sinter is not shown to recover.

The desktop gate passed at first (smembers `setTypeNext` 11.1% to 6.5%, row 86 code against this one, one sequential run each, user-mode only). EC2 did not reproduce it.

## A/B (run pv-ibpd-1210-1757, dt-r1..r10; dt-w discarded)

verdict.py (`dt.verdict.md`):

| workload | base ops/s | cand ops/s | delta | p | CoV base/cand | verdict |
|---|---|---|---|---|---|---|
| sinter* | 21,020 | 20,527 | -2.35% | 0.143 | 0.037/0.034 | NEUTRAL |
| sunion* | 3,051 | 3,056 | +0.16% | 0.579 | 0.015/0.012 | NEUTRAL |
| smembers* | 22,028 | 22,164 | +0.62% | 0.796 | 0.026/0.031 | NEUTRAL |
| lrange100 | 134,709 | 131,886 | -2.10% | 0.123 | 0.036/0.046 | NEUTRAL |
| hgetall | 20,619 | 20,252 | -1.78% | 0.089 | 0.039/0.039 | NEUTRAL |

paired.py (`dt.paired.md`): lrange100 -5.35% 3/10 p=0.049 LOSS; hgetall -2.43% 2/10; sinter -1.96% 3/10 p=0.19; smembers -0.45% 4/10; sunion +0.17% 5/10. Paired verdict: LOSS.

## Profiles (prof-base / prof-cand, 60 s, perf 30 s from 20 s; `perf/pv-ibpd-1210-1757/`)

| workload | frame | base | cand | row 86 cand |
|---|---|---|---|---|
| smembers | hashtableNext / iterNext + NextBatch | 23.6 + 0 | 7.0 + 6.2 | 9.3 + 6.2 |
| smembers | setTypeNext self | 3.1 | 8.6 | 8.6 |
| smembers | sdslen | 4.8 | 4.9 | - |
| smembers | IPC | 3.20 | 3.06 | 3.02 |
| sinter | findKeyInBucketSSE2 | 8.7 | 8.1 | 9.2 |
| sinter | setTypeNext self | 2.7 | 4.7 | - |
| sinter | IPC | 2.61 | 2.67 | 2.49 |

## Correctness

- `make`: no warnings.
- `make -C src test-unit` (GTEST_CFLAGS=-I/usr/local/include GTEST_LIBS="-L/usr/local/lib64 -lgtest -lgmock -lpthread"): 993/993, including row 86's next_batch tests.
- `./runtest --clients 4 --baseport 23000` unit/type/set, hash, zset, unit/keyspace, unit/scan: 744 ok, 0 err.
- `--valgrind` unit/type/set: 123 ok, 0 err.

## Commands

`run.sh pv-ibpd-1210-1757` (up, setup, dt-w, 10 rounds, profiles cand then base, collect, down); `verdict.py $(cat dt.files) --targets sinter,sunion,smembers`; `paired.py` same. Desktop gate: `gate.sh ref smembers sinter; gate.sh cand smembers sinter` (`desktop-gate/`). Spend: $3.46 actual (`vph cost`).
