# perf-hgetall-double-buffer

**Verdict: WIN** for the double-buffer variant (`cand`, `d389745a`, branch `perf-hgetall-double-buffer`),
stacked on #271 (`perf-hgetall-entry-lines` head `ef4d2d9224fd94ce54fbb26db6c79791c25ad9d2`).
Paired HGETALL +4.50% (10/10 rounds, Wilcoxon p = 0.002); verdict.py NEUTRAL (+6.75%, MW p = 0.063,
no LOSS, no INCONCLUSIVE), upgraded by the paired WIN per HARNESS.md "Paired test".
**NEUTRAL** for variant B, `HGETALL_PREFETCH_BATCH` 32 (`cand32`, `2fc6b438`, branch
`perf-hgetall-double-buffer-b32`). HYPOTHESES.md row 42.

## Change

`hashTypeReplyNonVolatileHashtable` (`src/t_hash.c`) keeps #271's three per-batch loops but holds two
batch arrays: phase 1 (collect + prefetch entry lines) moves into `hashTypeCollectPrefetchBatch`, and the
loop runs phase 2 (value prefetch) of batch N, then phase 1 of batch N+1, then phase 3 (emit) of batch N.
The first entries of each batch now get the previous batch's emit as lead time.

## A/B

Run `pv-hdb-1210-0206`, one host pair (c7i.4xlarge server, c7i.8xlarge loadgen, us-west-2a, cluster
placement, AMI ami-024353d98924e8cab, kernel 6.18.65-133.194), no host drift. valkey-benchmark, io-threads 1,
pv-dt fill unchanged. Spec `pv-dt-hdb.yaml`: three build variants base, cand, cand32; workloads hgetall,
hvals (targets), hkeys (reached by the change, must not lose), smembers (unrelated control).
**10 rounds decided before the first round** (expected +2-5%, under hgetall's ~4% MDE), after one
discarded warm-up round `hdb-w-r1`. Each round runs all three variants in one of six orders
(`run.sh`; every pair of variants is first in 3 of every 6 rounds, rounds 7-10 repeat orders 1-4).
Bench `hdb-r1..10`. Each candidate judged against base separately.

### cand (double buffer) vs base: verdict.py (`cand.verdict.md`)

| workload | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | verdict |
|---|---|---|---|---|---|---|---|
| hgetall* | 25,931 | 27,682 | +6.75% | 0.063 | 0.045/0.055 | 2.311/2.143 | NEUTRAL |
| hvals* | 35,977 | 36,402 | +1.18% | 0.009 | 0.035/0.019 | 1.875/1.927 | NEUTRAL |
| hkeys | 50,626 | 54,222 | +7.10% | 0.023 | 0.052/0.054 | 1.327/1.223 | NEUTRAL |
| smembers | 25,304 | 24,849 | -1.80% | 0.089 | 0.051/0.053 | 2.599/2.655 | NEUTRAL |

### cand vs base: paired.py (`cand.paired.md`)

| workload | rounds | median ratio | cand>base | p (Wilcoxon) | verdict |
|---|---|---|---|---|---|
| hgetall (target) | 10 | +4.50% | 10/10 | 0.0020 | WIN |
| hvals (target) | 10 | +1.20% | 10/10 | 0.0020 | NEUTRAL |
| hkeys | 10 | +5.93% | 10/10 | 0.0020 | WIN |
| smembers (control) | 10 | -1.47% | 2/10 | 0.0488 | NEUTRAL |

Control rule: smembers |-1.47%| is under half of hgetall's +4.50%. hkeys is not treated as a control:
the fields-only path runs the same loop (decision recorded per the brief, "hkeys reached"). paired.py
does not implement the control rule; it was applied by hand. Pooled CoV is 4.5-5.5% this run (higher
than the plan A/A), which is why verdict.py's Mann-Whitney does not reach p < 0.01 while every round
favors cand.

### cand32 vs base (`cand32.verdict.md`, `cand32.paired.md`)

| workload | MW delta | MW p | paired median | cand>base | paired p | verdict |
|---|---|---|---|---|---|---|
| hgetall* | +3.31% | 0.190 | +1.14% | 8/10 | 0.0371 | NEUTRAL |
| hvals* | +1.03% | 0.280 | +0.33% | 7/10 | 0.0488 | NEUTRAL |
| hkeys | +4.91% | 0.063 | +4.34% | 9/10 | 0.0488 | NEUTRAL |
| smembers | -2.89% | 0.043 | -2.88% | 2/10 | 0.0137 | NEUTRAL |

## Profile (hgetall, 60 s, perf 30 s from 20 s in, benches `prof-base`, `prof-cand`, `prof-cand32`)

`perf/pv-hdb-1210-0206/`, `prof_summary.py --within genericHgetallCommand`; perf stat over 30 s.

| | base | cand | cand32 |
|---|---|---|---|
| sdsGetAuxBit (self) | 10.44% | 1.80% | 6.61% |
| memmove | 17.76% | 17.52% | 16.91% |
| _addReplyPayloadToList (self) | 8.38% | 10.51% | 8.65% |
| hashtableNext (self) | 8.17% | 8.82% | 8.43% |
| loop self (helper + collect) | 6.13% | 7.03% | 7.98% |
| instructions (30 s) | 50.9 G | 52.9 G | 52.5 G |
| IPC | 2.76 | 2.81 | 2.78 |

The header stall row 42 targeted is gone (10.4% to 1.8%; `sdsGetAuxBit <- entryHasValuePtr` 7.6% to
1.3% via `prof_callers.py`) for +3.9% instructions in a fixed 30 s window while serving more ops
(inferred: instructions per op flat). The ring (row 33) hid the same stall for +11%. Time moved to the
reply build (`_addReplyPayloadToList`, `_addReplyToBufferOrList`). Batch 32 only halves the number of
batch starts, so it removes about a third of the stall.

hvals gains only +1.2% while hgetall gains +4.5% (inferred: HVALS emits half the bulk strings per entry,
so the emit of the previous batch is shorter lead time; not profiled).

## Correctness

`make` (no new warnings, both variants). `./runtest --single unit/type/hash --single unit/hashexpire
--clients 4 --baseport 23600` (cand) and `--baseport 23700` (cand32): 595 passed, 0 failed each
(`tcl.log`, `tcl-b32.log`). `check_contents.py`: HGETALL/HKEYS/HVALS against inserted contents for
hashtable-encoded hashes of 1-69, 100, 600 and 1000 fields x 1/40/64/120 B values (batch partial fill
and the second buffer): 0 mismatches of 288 on each build.

## Commands

```bash
./run.sh    # vph up/setup pv-dt-hdb.yaml, wait tests-ok, hdb-w-r1 (discarded), hdb-r1..10 rotated, prof base/cand/cand32, collect, down
~/perf-valkey/kit/bin/verdict.py $(cat hdb.files) --cand cand --targets hgetall,hvals
~/perf-valkey/kit/bin/paired.py  $(cat hdb.files) --cand cand --targets hgetall,hvals
# same with --cand cand32
```

Cost: $4.18 (`vph cost`, run down).
