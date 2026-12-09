# mainthread-batch-fix: WIN (fixes the #273 CLIENT KILL crash, gain holds)

#273 crashed with io-threads off when a batched `CLIENT KILL` freed a client that was being
read. Two reads flush the batch while holding a client: the pipelined branch of
`batchClientRead` (then `prefetchCommandQueueKeys(c)` and `processPendingCommandAndInputBuffer(c)`)
and the order-keeping flush in `readQueryFromClient` before a non-batched read (then the whole
read path). Fix: save `c->id` before the flush and stop if `lookupClientByID(id)` is NULL after it,
the pattern `handleReadJobs()` (`src/io_threads.c:1239`) already uses for io-threads.
Re-measured: mix-p1 +7.0%, big-4k +6.1%, mix-p16 flat, 10/10 rounds positive on both targets.

- Branch `perf-mainthread-batch-fix` = `perf-mainthread-batch-prefetch` (#273, fast-forwarded):
  `830a78d8f` (fix + tests), `c1780a5cb` (test made deterministic). Measured: `c1780a5cb5856dfe0550414b6b96deafc8931bbd`.
- Base: valkey-io/valkey unstable `c436cab4af62d73be3b8ff4ddf8e13ca08a65788`.
- Run: `pv-mtbfix2-1209-1820` (warm-up `cc-w`, discarded; `cc-r1..10`; profiles `profc`, `profb`).
  `pv-mtbfix-1209-1754` is void: `vph setup` refused the short SHA `830a78d8f` (no rounds, ~$0.04).

## Root cause

valgrind on a `MALLOC=libc` build of #273 head `699e39a6a` under `repro.py`:

```
Invalid read of size 4
   at 0x4D80D1: prefetchCommandQueueKeys (networking.c:4677)
   by 0x4E20FA: batchClientRead (networking.c:4941)
   by 0x4E20FA: readQueryFromClient (networking.c:4956)
 Address 0x5e6e580 is 432 bytes inside a block of size 616 free'd
```

The crash in the earlier report (`processCommand+0x79d` from `processPendingCommandAndInputBuffer`)
is the same freed client, one call later. `freeClient` frees a client synchronously unless it is
protected, has pending IO or is the current client; a client being read on the main thread is none
of these.

Other paths checked (by reading the code, not tested): a batched-but-not-run client that is
freed is removed from the batch by `unlinkClient` (`removeClientFromPendingCommandsBatch`), so
`CLIENT KILL`, client eviction, `clientsCron` timeouts and write errors are safe. `freeClientAsync`
leaves the client alive with `close_asap`; its batched command still runs, as on the io-threads
path. A batch slot is NULLed before its command runs, so the nested flush in the
`ProcessingEventsWhileBlocked` path of `beforeSleep` (busy scripts, `DEBUG RELOAD`) cannot run it
twice. MULTI/EXEC, blocking commands and `CLIENT PAUSE` do not free clients. The fix covers the
only two sites that touch a client after a flush.

Alternative not taken: `protectClient` around the flush. It removes and re-adds the read handler
(two `epoll_ctl` calls) on every pipelined read, which is the mix-p16 hot path; the id lookup is a
rax lookup and does not appear in the profiles (0 samples).

## Verdict

10 rounds, planned up front (as #273's v2). `verdict.py $(cat cc.files) --targets mix-p1,big-4k`. Drift: none. VERDICT: WIN

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| big-4k* | totals | 10/10 | 201,363 | 213,727 | +6.14% | 0.000 | 0.010/0.017 | 0.720/0.688 | -4.4% | WIN | tput +6.1%, p=0.000 |
| mix-p1* | totals | 10/10 | 233,985 | 250,373 | +7.00% | 0.000 | 0.010/0.018 | 0.585/0.530 | -9.4% | WIN | tput +7.0%, p=0.000 |
| mix-p16 | totals | 10/10 | 1,285,794 | 1,274,853 | -0.85% | 0.105 | 0.009/0.006 | 1.400/1.409 | +0.6% | NEUTRAL | \|tput\| < 2.0% or p=0.105 >= 0.01 |

`paired.py $(cat cc.files) --targets mix-p1,big-4k`: paired verdict WIN.

| workload | rounds | median ratio | cand>base | p (Wilcoxon) | verdict |
|---|---|---|---|---|---|
| big-4k (target) | 10 | +6.24% | 10/10 | 0.0020 | WIN |
| mix-p1 (target) | 10 | +6.89% | 10/10 | 0.0020 | WIN |
| mix-p16 | 10 | -0.44% | 3/10 | 0.3223 | NEUTRAL |

Control mix-p16 |delta| 0.44% is below half the smaller target delta. #273 v2
(`pv-mtbp-1209-1018`, other hosts, context only): mix-p1 +7.7%, big-4k +8.0%, mix-p16 -0.45%.

## Profiles (same run, 60 s, perf 30 s from 20 s in; `perf/pv-mtbfix2-1209-1820/`)

| | mix-p1 base | mix-p1 cand | big-4k base | big-4k cand |
|---|---|---|---|---|
| IPC | 1.08 | 1.20 | 0.98 | 1.08 |
| lookupKey (incl) | 9.43% | 2.14% | 7.60% | 1.14% |
| call (incl) | 19.14% | 9.56% | 23.76% | 14.31% |
| prefetchCommands (incl) | - | 3.13% | - | 2.59% |
| lookupClientByID | 0 | 0 | 0 | 0 |

Same shape as #273's profiles: key misses move into `prefetchCommands`; the kernel
(`_raw_spin_lock` 8%, `ena_start_xmit` 4%) still dominates.

## Correctness (desktop)

- `make`: no warnings.
- `repro.py` (`results/perf-mainthread-batch-tuning/repro/`): fixed 0/5 crashes (20 s each);
  #273 head 1/1 crashed (SIGSEGV, `processCommand+0x79d`).
- New tests in `tests/unit/networking.tcl` ("Main-thread batch: CLIENT KILL of a client read after
  it in the same iteration", "... of a blocked client ..."), io-threads 1 only. Both crash #273 head
  (`699e39a6a` binary, test file from the fix); both pass with the fix. The first uses `DEBUG SLEEP`
  to put both reads in one iteration; `pause_process` did not (it passed on #273 and valgrind showed
  no invalid access).
- `./runtest --single unit/fuzzer --baseport 23440`, 6 loops: 6/6 clean (#273: 6/6 crash).
- `./runtest --clients 4 --baseport 23400 --portcount 200 --skipunit integration/aof-multi-part --skipunit unit/tls --skipunit unit/mptcp`:
  6466 passed, 0 failed, 187/187 files.

## Commands

```
results/perf-mainthread-batch-fix/driver.sh pv-mtbfix2-1209-1820 c436cab4af62d73be3b8ff4ddf8e13ca08a65788 c1780a5cb5856dfe0550414b6b96deafc8931bbd
# next: prof pv-cc profc cand mix-p1,big-4k / prof pv-cc profb base mix-p1,big-4k / down
kit/bin/verdict.py $(cat cc.files) --targets mix-p1,big-4k
kit/bin/paired.py  $(cat cc.files) --targets mix-p1,big-4k
```

## Spend

pv-mtbfix-1209-1754 ~$0.04 (void), pv-mtbfix2-1209-1820 $5.49 (worst case $6.48, 3 h). `vph cost`: "rolling 24h worst case: $258.83 of $1000 limit".
