# perf-evict-usedmem: NEUTRAL

Base `c436cab4af62d73be3b8ff4ddf8e13ca08a65788` (upstream/unstable), candidate
`6e086d9ed64fd5d27556c58f42b840cf2a5d06b8` (branch `perf-evict-usedmem`, pushed before the run).
HYPOTHESES.md row 9. Upstream check 2026-12-09: no open PR for `performEvictions` / `used_memory`
duplicates this (#4118 touches only `call()`; #831, #4268 and #5667 are features).

The change removes the per-command used-memory sum from `performEvictions` when far below
maxmemory (profile below: its share of the io-threads main thread goes 2.06% to 0.43%), but the
A/B does not show a significant throughput change. iot-mix-p16 reads +4.06% (p=0.105, 7/10 rounds
ahead), under its ~5% MDE.

## A/B (EC2, cachecannon, HARNESS.md rules)

Run `pv-evum-1209-1455`, one c7i.4xlarge server and one c7i.8xlarge loadgen, us-west-2a, cluster
placement. **10 rounds decided before the first round** (expected 1-3%, under the iot MDE), each
A/B preceded by one discarded warm-up round (`cciot-w`, `cc-w`). No extension: no trigger fired.
The only target with delta >= +2% has p = 0.105, not < 0.10, and no side is INCONCLUSIVE.

Targets, pv-cc-iot (io-threads 4, maxmemory 24gb noeviction), benches `cciot-r1..10`:

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict |
|---|---|---|---|---|---|---|---|---|---|---|
| iot-mix-p1* | totals | 10/10 | 512,487 | 516,482 | +0.78% | 0.739 | 0.021/0.018 | 0.245/0.243 | -0.6% | NEUTRAL |
| iot-mix-p16* | totals | 10/10 | 1,263,798 | 1,315,102 | +4.06% | 0.105 | 0.036/0.039 | 1.486/1.445 | -2.8% | NEUTRAL |
| iot-mix-p16-2x (loadgen check) | totals | 10/10 | 1,245,099 | 1,326,740 | +6.56% | 0.011 | 0.035/0.039 | 1.474/1.396 | -5.3% | NEUTRAL |

Control, pv-cc mix-p1 only (io-threads 1, spec `pv-cc-mixp1.yaml`), w + 5 rounds `cc-r1..5`:

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict |
|---|---|---|---|---|---|---|---|---|---|---|
| mix-p1 | totals | 5/5 | 214,537 | 215,912 | +0.64% | 0.548 | 0.018/0.013 | 0.737/0.737 | +0.0% | NEUTRAL |

Overall: **NEUTRAL** (no LOSS, no target WIN). Host drift: none. Full tables
`pv-evum-1209-1455/cciot.verdict.md`, `cc.verdict.md`; per-round ratios
`pv-evum-1209-1455/cciot.rounds.md`. Within rounds, cand was ahead on iot-mix-p16 in 7/10 and on
-2x in 8/10, with swings from -8.1% (r8) to +12.6% (r7). That is consistent with a small real
effect (inferred) that this harness cannot separate from noise at 10 v 10. The -2x row agrees in
direction with mix-p16, so the loadgen is not hiding the effect. The paired test proposed in
HARNESS.md "Known gaps" is not adopted, so it was not applied.

## Profile (cand vs base, iot-mix-p16, after the A/B)

Benches `prof-cand`, `prof-base` (60 s, `pv-cc-iot-p16.yaml`), perf 30 s from 20 s in; files
`perf/pv-evum-1209-1455/prof-{base,cand}-mix-p16.*`. Shares of main-thread samples (the main
thread spins, so shares say where it spends time, not how much throughput a fix buys):

| frame | base | cand |
|---|---|---|
| `zmalloc_used_memory` self | 5.30% | 2.74% |
| ... under `call()` (#4118) | 3.12% | 2.36% |
| ... under `performEvictions` → `getMaxmemoryState` | 1.78% | 0 |
| ... under `beforeSleep` (cand: via `refreshUsedMemoryCache`) | 0.37% | 0.36% |
| ... under `handleReadJobs` → `refreshUsedMemoryCache` | - | 0.01% |
| `performEvictions` inclusive | 2.06% | 0.43% |

The sum moved out of `performEvictions` entirely. The new refresh in `handleReadJobs` costs 0.01%.
The `call()` sum is the remaining per-command one. Single-trial throughput under perf (context
only): base 1,264,926, cand 1,320,353 ops/s.

## Change

Commit `6e086d9ed64fd5d27556c58f42b840cf2a5d06b8` on `perf-evict-usedmem`, base
`c436cab4af62d73be3b8ff4ddf8e13ca08a65788`. 48 lines in `evict.c`, `zmalloc.c/h`, `server.c/h`,
`io_threads.c`.

- `zmalloc_thread_used_memory()` (`zmalloc.c`): the calling thread's own counter. It reads one
  cache line, which only the calling thread writes.
- `refreshUsedMemoryCache()` (`evict.c`): stores `zmalloc_used_memory()`, the main thread's own
  counter and `used_memory_external`. Called in `beforeSleep()` (reusing the sum it already took
  for `stat_peak_memory`, so no extra sum) and at the top of `handleReadJobs()` (`io_threads.c`)
  when maxmemory is set. That is once per set of at most 16 completed I/O-thread reads.
- `performEvictions()` first tries `usedMemoryFarBelowMaxmemory()`: estimate = cached sum + main
  thread delta + external delta. If estimate <= maxmemory - maxmemory/32, return EVICT_OK (through
  `update_metrics`, as before). Otherwise it runs the unchanged `getMaxmemoryState()` full check.

`getMaxmemoryState()`, `overMaxmemoryAfterAlloc()`, `zmalloc_used_memory()` and INFO are unchanged.
Module APIs (`VM_GetUsedMemoryRatio`, OOM checks), the eviction loop and `evictionTimeProc` all
keep the exact sum.

## Why eviction still triggers when it must

The estimate is exact for everything the main thread allocates or frees (its own counter) and for
module external memory. Counters are per-thread nets of alloc minus free, so the estimate's error
is only the net change in *other* threads' counters since the last refresh:

- **Frees by other threads** (lazyfree bio, I/O threads freeing reply buffers or argv) make the
  estimate too high. That is the safe direction: at worst a full sum runs when it was not needed.
- **Allocations by other threads**:
  - I/O-thread reads allocate query buffers. Every command the main thread runs after an I/O read
    goes through `handleReadJobs`, which refreshes first. A command's own query buffer, however
    large (a 512 MB bulk), is therefore always in the sum its check uses.
  - What is left is what I/O threads allocate for *other* clients while the main thread runs one
    handleReadJobs set (≤16 clients), plus module threads, since the last refresh. That is bounded
    by one event-loop iteration at most, because `beforeSleep()` refreshes every iteration.
  - Near the limit the shortcut does not apply: within maxmemory/32 (768 MB at 24 GB, 32 MB at
    1 GB) every command takes the exact path as before. To act on a stale estimate wrongly, other
    threads would need to allocate more than maxmemory/32 net within one iteration, for clients
    other than the ones being run.

What changes, exactly: when used memory is more than maxmemory/32 below the limit, a command's
maxmemory check no longer sees memory that I/O or module threads allocated for other clients since
the last refresh. In the worst case that check returns OK when the exact sum would already be over
the limit, so a write that should get OOM, or a needed eviction, is delayed by at most the rest of
one event-loop iteration. Upstream's check is already a racy snapshot: I/O threads keep allocating
while it runs, and a command can allocate any amount after it.

INFO `used_memory` is unchanged (it calls `zmalloc_used_memory()`). `stat_peak_memory` sampling is
unchanged (beforeSleep still samples, `call()` still samples until #4118).

Tests that check eviction behavior run near the limit, so they take the exact path (inferred):
`unit/maxmemory` passes with and without `--io-threads` (failures below are on base too).

## #4118 plus this

valkey-io/valkey#4118 removes the per-command sum in `call()` (`server.c:4477`). Without it, the
per-command sums left are `call()` (#4118) and `performEvictions()` (this change, when far below
maxmemory). With both: `beforeSleep()` runs once per iteration and `handleReadJobs()` once per ≤16
completed reads. `writeToClient` sums only when a write passes NET_MAX_WRITES_PER_EVENT
(`networking.c:3287`). Near maxmemory, `performEvictions` still sums on every command, as
upstream does.

## Correctness

- `make`: no warnings in changed files (build log clean).
- `./runtest --clients 4 --baseport 23400 --single unit/maxmemory --single unit/info --single unit/memefficiency`
  on cand: **all 111 passed** (`tcl-cand-plain.log`). A first attempt had an `[exception]` because a
  second runtest shared `tests/tmp` in the same worktree; rerun alone, clean.
- Same with `--io-threads` (my addition: the change only matters with io-threads): cand 106 ok,
  2 failures, **identical on base** (`tcl-cand-iothreads.log`, `tcl-base-iothreads.log`), so
  pre-existing, not fixed:
  - `stats: client input and output buffer limit disconnections` (unit/info): `Expected '0' to be equal to '1'`
  - `eviction due to output buffers of many MGET clients, client eviction: true` (unit/maxmemory)
- Desktop (quick check, not a measurement): perf on valkey-benchmark -P 16, io-threads 4,
  maxmemory 1gb shows no `zmalloc_used_memory` under `performEvictions`.

## Commands

```bash
RUN=pv-evum-1209-1455
~/perf-valkey/kit/bin/budget.sh 6.48
nohup results/perf-evict-usedmem/run-ab.sh $RUN c436cab4af62d73be3b8ff4ddf8e13ca08a65788 \
  6e086d9ed64fd5d27556c58f42b840cf2a5d06b8 > results/perf-evict-usedmem/$RUN.log 2>&1 &
# 16:42: rounds took 11.4 min, not 8, so control-then-profile would end 5 min before host
# expiry. Driver SIGKILLed (its EXIT trap did not fire, ab.sh kept running r7..r10), and
# run-rest.sh took over: profiles first, then the control. Same hosts, same builds.
nohup results/perf-evict-usedmem/run-rest.sh $RUN <ab.sh pid> > results/perf-evict-usedmem/$RUN.rest.log 2>&1 &
kit/bin/verdict.py $(cat pv-evum-1209-1455/cciot.files) --targets mix-p1,mix-p16
kit/bin/verdict.py $(cat pv-evum-1209-1455/cc.files)
```

Spend: run `$6.05` (vph cost); rolling 24h worst case $293.59 of $1000 after.

## New hypotheses

None from this profile that is not already listed. What remains of the sum is #4118's `call()`
read. canParseCommand (8.7-9.4%), spscIsFull (7.2-7.7%) and `__rdtsc` (5.9-6.3%) are still the
large main-thread items.
