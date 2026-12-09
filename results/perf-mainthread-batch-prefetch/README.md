# mainthread-batch-prefetch: WIN

With io-threads off, `readQueryFromClient` reads and parses a client the way an I/O thread
would, then queues a single-command read in the existing prefetch batch (`memory_prefetch.c`).
The batch runs when full (`prefetch-batch-max-size`, default 16) and at the top of
`beforeSleep`. Key lookups of all clients read in one event loop iteration miss together instead
of one after another. Pipelined reads (more than one command parsed) run at once with their own
queue prefetch, as before.

- Branch `perf-mainthread-batch-prefetch` on madolson/valkey. Code: `72ec4461a` (v2, measured).
  v1 `e5d2653d7` batched pipelined reads too (2 rounds only, below).
- Base: valkey-io/valkey unstable `c436cab4af62d73be3b8ff4ddf8e13ca08a65788`.
- Run: `pv-mtbp-1209-1018` (benches cc-r1..2 = v1, cc2-r1..10 and dt-r1..5 = v2, profb, profc).

## Verdict (verdict.py)

`verdict.py $(cat cc2.files) --targets mix-p1,big-4k`, 10 rounds (planned up front: expected win
near the mix-p1 MDE). Drift: none. VERDICT: WIN

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| big-4k* | totals | 10/10 | 194,670 | 210,289 | +8.02% | 0.000 | 0.017/0.022 | 0.774/0.714 | -7.8% | WIN | tput +8.0%, p=0.000 |
| mix-p1* | totals | 10/10 | 228,422 | 246,049 | +7.72% | 0.000 | 0.020/0.014 | 0.651/0.546 | -16.1% | WIN | tput +7.7%, p=0.000 |
| mix-p16 | totals | 10/10 | 1,211,889 | 1,206,423 | -0.45% | 0.631 | 0.012/0.030 | 1.482/1.482 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.631 >= 0.01 |

`verdict.py $(cat dt.files)` (controls, 5 rounds, `docs/specs/pv-dt-mtbp.yaml` = pv-dt cut
to sinter, lrange100, hset). Drift: none. VERDICT: NEUTRAL

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| hset | HSET h:__rand_int__ f:__rand_int__ __dat | 5/5 | 196,722 | 211,310 | +7.42% | 0.032 | 0.032/0.023 | 0.463/0.431 | -6.9% | NEUTRAL | |tput| < 2.0% or p=0.032 >= 0.01 |
| lrange100 | LRANGE l:__rand_int__ 0 99 | 5/5 | 141,658 | 142,698 | +0.73% | 0.841 | 0.029/0.015 | 0.599/0.599 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.841 >= 0.01 |
| sinter | SINTER s:__rand_int__ s:__rand_int__ | 5/5 | 22,450 | 22,657 | +0.92% | 0.222 | 0.015/0.017 | 2.543/2.519 | -0.9% | NEUTRAL | |tput| < 2.0% or p=0.222 >= 0.01 |

hset is not unrelated: it is a single-key pipeline-1 command, so the change reaches it
(+7.4%, p=0.032). sinter and lrange100 are command-bound and flat. No workload is a LOSS.

Latency, median over trials (max of GET/SET per trial; at saturation, HARNESS.md "Known gaps"):

| workload | n | p50 ms base | p50 ms cand | p99 ms base | p99 ms cand |
|---|---|---|---|---|---|
| big-4k | 10/10 | 0.491 | 0.456 | 0.774 | 0.714 |
| hset | 5/5 | 0.247 | 0.231 | 0.463 | 0.431 |
| lrange100 | 5/5 | 0.311 | 0.311 | 0.599 | 0.599 |
| mix-p1 | 10/10 | 0.422 | 0.397 | 0.651 | 0.546 |
| mix-p16 | 10/10 | 1.265 | 1.269 | 1.482 | 1.482 |
| sinter | 5/5 | 2.191 | 2.175 | 2.543 | 2.519 |

v1 (`e5d2653d7`, pipelined reads batched too), 2 rounds, abandoned after mix-p16 read -5.1%:

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| big-4k* | totals | 2/2 | 199,698 | 204,810 | +2.56% | 0.333 | 0.002/0.023 | 0.757/0.745 | -1.6% | INCONCLUSIVE | trials 2/2 < 5 |
| mix-p1* | totals | 2/2 | 221,082 | 244,483 | +10.58% | 0.333 | 0.056/0.001 | 0.686/0.565 | -17.6% | INCONCLUSIVE | trials 2/2 < 5 |
| mix-p16 | totals | 2/2 | 1,182,523 | 1,121,964 | -5.12% | 0.333 | 0.003/0.010 | 1.523/1.597 | +4.9% | INCONCLUSIVE | trials 2/2 < 5 |

## Profiles (same run, 60 s bench, perf 30 s from 20 s in; `perf/`)

| | mix-p1 base | mix-p1 cand | big-4k base | big-4k cand |
|---|---|---|---|---|
| IPC | 1.09 | 1.24 | 0.99 | 1.11 |
| lookupKey (incl) | 11.02% | 2.31% | 8.64% | 0.87% |
| findKeyInBucketSSE2 (self) | 4.74% | 0.27% | 3.92% | 0.27% |
| objectEmbeddedData (self) | 4.31% | 0.78% | 3.39% | 0.11% |
| sdsType (self) | 2.54% | 0.17% | 4.42% | 0.21% |
| call (incl) | 21.38% | 10.88% | 27.78% | 15.20% |
| prefetchCommands (incl) | - | 3.43% | - | 3.60% |

The misses moved into `prefetchCommands` (3.4%: `_mm256_maskz_sub_epi8` 1.8%,
`hashtableIncrementalFindStep` 1.3%). Kernel networking still dominates
(`_raw_spin_lock` 7.9%, `ena_start_xmit` 4.7%).

## Behavior notes for review

- Excluded from batching: io-threads active, `ProcessingEventsWhileBlocked`, TLS and RDMA
  (`connUpdateStateMayInvokeHandlers`), replicas, primary, replicated clients, lua debug,
  slot-migration clients, clients that `canParseCommand` refuses (blocked, pending command,
  close_asap), clients with queued commands. `prefetch-batch-max-size` 0 or 1 takes the old path.
- Order across clients: a non-batched read flushes the batch first. The batch also runs at the
  top of the `ProcessingEventsWhileBlocked` path of `beforeSleep`, so a command read before a
  busy script (e.g. SCRIPT KILL) can run during it (reasoned from the io-threads path, not tested directly).
- Time events (serverCron) can run while clients sit in the batch, between file events and
  `beforeSleep`.
- `io_threaded_total_prefetch_batches`/`_entries` in INFO now count main-thread batches too.
- The batch is allocated at startup with io-threads 1 (`InitServerLast`).

## Correctness (desktop, v2)

- `make`: no warnings.
- `./runtest --clients 4 --baseport 23000 --portcount 200 --skipunit integration/aof-multi-part --skipunit unit/tls`:
  6421 passed, 0 [err]. The run ended with a TIMEOUT: `unit/mptcp` never finished, and it
  hangs on base `c436cab4a` too (`--single unit/mptcp`, killed after 300 s).
- Not run: `integration/aof-multi-part` and `unit/tls` use Tcl `try`; the desktop has Tcl 8.5.13.
- v1 ran 6040 ok, 0 err through 163/190 files before the Tcl 8.5 abort (`runtest-v1.log`).

## Commands

```
results/perf-mainthread-batch-prefetch/driver.sh  pv-mtbp-1209-1018 c436cab4a... e5d2653d7...   # up, setup, cc 2 rounds (v1), killed
results/perf-mainthread-batch-prefetch/driver2.sh pv-mtbp-1209-1018 c436cab4a... 72ec4461a...   # re-setup cand=v2, cc2 5, dt 5, cc2 10, profc, profb, down
kit/bin/verdict.py $(cat cc2.files) --targets mix-p1,big-4k
kit/bin/verdict.py $(cat dt.files)
```

## Spend

pv-mtbp-1209-1018: worst case $8.64 (4 h), actual $6.98. `vph cost`: "rolling 24h worst case: $223.95 of $1000 limit".
