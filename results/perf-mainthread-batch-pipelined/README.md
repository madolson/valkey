# perf-mainthread-batch-pipelined (HYPOTHESES.md row 37): LOSS

Batching a pipelined main-thread read whenever its queue fits the batch's remaining room loses
mix-p16 -3.6% (p=0.004, cand lower in 10/10 rounds). mix-p1 (control) is flat.

Change (`162bf8ff1`, on top of #273 head `699e39a6a`): in `batchClientRead`
(`src/networking.c`), a client with queued commands joins the main-thread prefetch batch when
`queued + 1 <= getCommandsBatchRoom()` (new, `src/memory_prefetch.c`: keys left in the batch, one
key per command assumed); otherwise the batch is flushed and the client runs with
`prefetchCommandQueueKeys`, as in #273.

Why it loses (inferred, not profiled): at pipeline 16 a full read is 16 commands, which exactly
fits an empty 16-key batch, so most mix-p16 reads take the batch path (`prefetchCommands` for one
client, plus waiting in the batch for partial reads) instead of the queue prefetch. That is what
#273 v1 did, and v1 read mix-p16 -5.1% over 2 rounds. Only a strict "fits with room to spare" rule
would leave full pipelines on the queue prefetch, and then the change only acts at depths 2-14,
which no profile in the matrix has. No mixed-depth workload was run: a vph cachecannon workload is
one config (one `pipeline_depth`) per loadgen process, so two depths need a custom-tool wrapper
and its own result parser; not cheap, and the LOSS on mix-p16 already decides the row.

## A/B

Run `pv-mtbpl37-1209-1435`, c7i.4xlarge server / c7i.8xlarge loadgen, us-west-2a. Spec
`pv-cc-p.yaml` (pv-cc minus big-4k). Warm-up bench `pl-w` (both variants, discarded), then 10
alternating rounds `pl-r1..10`, 10 planned before the first round (expected win under mix-p16's
~2% MDE). base = #273 head `699e39a6a38f1437da2328ac8ab18f4574c518f7`, cand =
`162bf8ff15d5c8332041c41357200f4069eaf925`.

`verdict.py $(cat pl.files) --targets mix-p16`: VERDICT: LOSS. Drift: none.

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| mix-p1 | totals | 10/10 | 242,394 | 242,155 | -0.10% | 0.971 | 0.025/0.020 | 0.567/0.579 | +2.1% | NEUTRAL | |tput| < 2.0% or p=0.971 >= 0.01 |
| mix-p16* | totals | 10/10 | 1,159,350 | 1,117,678 | -3.59% | 0.004 | 0.023/0.028 | 1.560/1.618 | +3.7% | LOSS | tput -3.6%, p=0.004 |

Per round, mix-p16 cand/base: -1.8, -3.4, -6.2, -3.8, -2.7, -7.1, -2.9, -4.5, -4.2, -1.8%.

## Commands

```
results/perf-mainthread-batch-pipelined/driver37.sh pv-mtbpl37-1209-1435 699e39a6a38f1437da2328ac8ab18f4574c518f7 162bf8ff15d5c8332041c41357200f4069eaf925
kit/bin/verdict.py $(cat pl.files) --targets mix-p16
```

## Correctness (desktop)

- `make`: no warnings.
- `./runtest --clients 4 --baseport 23200 --single unit/networking --single unit/info --single unit/protocol --single unit/quit --single unit/socket-prioritization --single unit/obuf-limits --single unit/io-threads --single unit/auth`: 124 passed, 0 failed. (`unit/pipeline` from the brief does not exist.)
- Full suite as #273 ran it (`--skipunit integration/aof-multi-part --skipunit unit/tls --skipunit unit/mptcp`): 6417 ok, 0 [err] through 179/187 files, then the server crashed in `unit/fuzzer` (solo) and the run aborted.
- **The fuzzer crash is #273's, not this change's.** `./runtest --clients 1 --single unit/fuzzer`, 6 tries each: upstream `c436cab4a` 0/6 crash, #273 `699e39a6a` 6/6, this branch 4/6. Same stack every time: SIGSEGV in `processCommand` (`server.c:4741`, `c->argv[0]`) from `processPendingCommandAndInputBuffer` from `readQueryFromClient`; the current client, last command `client|kill`, is already freed when the crash report prints it. Inferred: `batchClientRead` (or the flush in `readQueryFromClient`) runs `processClientsCommandsBatch()`, a batched `CLIENT KILL` frees the client being read, and the caller then uses it.
