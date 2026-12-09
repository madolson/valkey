# perf-hgetall-pipelined-batches

**Verdict: LOSS** (`80fb8277`, stacked on #271 `ef4d2d92`). HVALS +3.67%, but HGETALL -1.54% and
HKEYS -3.03% (p = 0.001), 10 v 10. HYPOTHESES.md row 33.

## Change

`hashTypeReplyNonVolatileHashtable` (`src/t_hash.c:2195`) drops the batch-of-16 loop for a
software-pipelined ring of 16: prefetch an entry when `hashtableNext` returns it, read and prefetch
its value pointer 8 entries later, emit it 16 entries later. At the end of the hash the pending
value prefetches are flushed. The batch-size fallback (`HGETALL_PREFETCH_BATCH` 32) was not run:
no second A/B after seeing results.

## A/B

Run `pv-hpb-1209-1432`, one host pair (c7i.4xlarge server, c7i.8xlarge loadgen, us-west-2a,
cluster placement). base = `perf-hgetall-entry-lines` head `ef4d2d9224fd94ce54fbb26db6c79791c25ad9d2`,
cand = `80fb827731154e72ade5c44d60ae83aea06f65de`. valkey-benchmark, io-threads 1, pv-dt fill unchanged,
spec `pv-dt-hpb.yaml` (hgetall, hvals targets; hkeys, smembers controls). **10 rounds decided before
the first round** (expected win under hgetall's ~4% MDE), after one discarded warm-up round
`hpb-w-r1`. Bench `hpb-r1..10`, `hpb.verdict.md`.

| workload | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | verdict |
|---|---|---|---|---|---|---|---|
| hgetall* | 23,021 | 22,667 | -1.54% | 0.000 | 0.008/0.007 | 2.739/2.799 | NEUTRAL |
| hvals* | 31,709 | 32,874 | +3.67% | 0.000 | 0.016/0.014 | 2.063/2.011 | WIN |
| hkeys | 44,714 | 43,358 | -3.03% | 0.001 | 0.021/0.013 | 1.555/1.607 | LOSS |
| smembers | 21,599 | 21,875 | +1.28% | 0.002 | 0.009/0.007 | 3.071/3.031 | NEUTRAL |

hkeys was listed as a control, but the change reaches it (the fields-only path runs the same loop),
so its loss is the change, not a layout artifact (inferred from code reach). hgetall's -1.54% is
under the 2% gate but p < 0.001: a small real loss.

## Profile (hgetall, 60 s, perf 30 s from 20 s in, benches `prof-base`, `prof-cand`)

Main-thread shares; `perf/pv-hpb-1209-1432/`, `prof_summary.py --within genericHgetallCommand`,
`prof_callers.py`.

| | base | cand |
|---|---|---|
| sdsGetAuxBit (self) | 10.5% | <1% |
| entry header read (sdsGetAuxBit + entryGetValue, inclusive under the helper) | 13.0% | 9.6% |
| hashtableNext (inclusive) | 13.0% | 14.9% |
| memmove | 17.0% | 15.9% |
| instructions (perf stat, 30 s) | 43.3 G | 48.2 G |
| IPC | 2.68 | 2.93 |

The pipeline hides part of the header miss (~3.4 points), as row 33 predicted. It pays with 11%
more instructions over a similar cycle count: per-entry ring bookkeeping and loop control
interleaved with `hashtableNext`, where the batch form ran three tight loops. For HGETALL that nets
slightly negative; HKEYS has no value stage and no stall to hide, so it only pays.

## Correctness

`make` (no new warnings). `./runtest --single unit/type/hash --single unit/hashexpire --clients 4
--baseport 23000`: 595 passed, 0 failed (`tcl.log`). Local check: HGETALL/HKEYS/HVALS against the
inserted contents for hashtable-encoded hashes of 1-40, 100, 600 and 1000 fields with 1-120 B
values (ring partial fill and drain): all match.

## Commands

```bash
./run.sh    # vph up/setup pv-dt-hpb.yaml, wait tests-ok, ab.sh hpb-w 1 (discarded), ab.sh hpb 10, prof base/cand, down
~/perf-valkey/kit/bin/verdict.py $(cat hpb.files) --targets hgetall,hvals
```

Cost: $2.79 (`vph cost`, run down).
