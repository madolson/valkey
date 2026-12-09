# perf-hgetall-entry-lines

**Verdict: WIN** (v2, `3661f931`). HGETALL +18.3%, HVALS +24.3% (both p = 0.008, 5 v 5), HKEYS and controls flat.

## Change

`hashTypeReplyNonVolatileHashtable` (`src/t_hash.c`) prefetches each batched entry's first line in
phase 1 and the value pointer in phase 2. With the profile's shape (field `f:<12d>`, 14 B, plus a
64 B value) the entry embeds its value: 1 B sdshdr5 + 15 B field + 3 B sdshdr8 + 65 B value = 84 B,
jemalloc class 96, entry pointer at alloc + 1 (`src/entry.c:9-40`, `entryReqSize` `:243`). The value
starts at alloc + 19, on the first line, so phase 2's `valkey_prefetch(value)` re-prefetched a line
phase 1 already asked for, and the value's tail on the second line missed in phase 3.

Phase 1 now also prefetches `entry + CACHE_LINE_SIZE` when values are emitted. No length is read
in phase 1.

- v1 `6504a1ed`: second-line prefetch always. HKEYS -3.67% (p = 0.095): the field sits on line 1, so
  the extra prefetch was pure cost.
- v2 `3661f931`: second-line prefetch only with `OBJ_HASH_VALUE` (HGETALL, HVALS). This is the result.

## A/B

Run `pv-hel-1209-1054`, one host pair (c7i.4xlarge server, c7i.8xlarge loadgen, us-west-2a, cluster
placement), base `c436cab4af62d73be3b8ff4ddf8e13ca08a65788`. valkey-benchmark, io-threads 1,
pv-dt fill unchanged, workloads cut to hgetall, hvals, hkeys (targets) and smembers, lpush
(controls); spec `pv-dt-hel.yaml` / `pv-dt-hel2.yaml` (adds variant cand2 = v2).

v2 (bench `hel2-r1..5`, `hel2.verdict.md`):

| workload | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | verdict |
|---|---|---|---|---|---|---|---|
| hgetall* | 20,909 | 24,740 | +18.32% | 0.008 | 0.008/0.021 | 3.007/2.583 | WIN |
| hvals* | 26,987 | 33,554 | +24.33% | 0.008 | 0.033/0.034 | 2.167/1.943 | WIN |
| hkeys* | 46,511 | 46,039 | -1.01% | 0.690 | 0.032/0.031 | 1.471/1.503 | NEUTRAL |
| lpush | 187,388 | 189,941 | +1.36% | 0.690 | 0.032/0.034 | 0.431/0.431 | NEUTRAL |
| smembers | 22,869 | 23,130 | +1.14% | 0.310 | 0.030/0.025 | 2.887/2.839 | NEUTRAL |

v1 (bench `hel-r1..5`, `hel5.verdict.md`): hgetall +15.59% (p = 0.008), hvals +22.18% (p = 0.008),
hkeys -3.67% (p = 0.095), lpush +2.15% (p = 0.421), smembers +0.72% (p = 0.841).

## Profile (hgetall, 60 s, perf 30 s from 20 s in, benches `prof-base`, `prof-cand2`)

Shares of main-thread samples under `genericHgetallCommand`; `perf/pv-hel-1209-1054/`.

| symbol | base | v2 |
|---|---|---|
| memmove (reply copy) | 40.5% | 15.9% |
| sdsGetAuxBit (phase 2 first read of entry) | 10.1% | 10.4% |
| _addReplyBulkCBufferFused | 7.4% | 9.4% |
| hashtableNext | 6.8% | 8.9% |
| prefetchBucketEntries | 2.4% | 6.3% |
| IPC (perf stat, whole process) | 2.24 | 2.72 |

Time left the value copy. `sdsGetAuxBit` still stalls: phase 2 reads entry 0 right after phase 1
issued its prefetch, so the first entries of each batch get little lead time (inferred).

## Correctness

`make` (no new warnings); `./runtest --single unit/type/hash --single unit/hashexpire --clients 4
--baseport 23200` on v1 and v2: 595 passed, 0 failed each (`tcl.log`, `tcl2.log`).

## Commands

```bash
./up.sh     # vph up/setup pv-dt-hel.yaml, then kit/bin/ab.sh RUN pv-dt-hel.yaml hel 5
./ab2.sh    # vph setup pv-dt-hel2.yaml (adds cand2), 5 alternating rounds base/cand2, bench hel2
~/perf-valkey/kit/bin/verdict.py $(cat hel.files) --targets hgetall,hvals,hkeys
~/perf-valkey/kit/bin/verdict.py $(cat hel2.files) --cand cand2 --targets hgetall,hvals,hkeys
./prof.sh base; ./prof.sh cand2
```

Cost: about $3.27 (`vph down`).
