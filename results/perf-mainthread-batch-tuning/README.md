# perf-mainthread-batch-tuning (HYPOTHESES.md rows 39 and 37)

## Row 39: `prefetch-batch-max-size` 32 vs 16 on #273: NEUTRAL

32 reads mix-p1 +1.2% (p=0.14), big-4k +0.3%, mix-p16 -0.1%. Nothing reaches +2% at p < 0.01,
and mix-p1's +1.2% is under its ~4% MDE, so this says nothing either way below ~2%. Keep the
default at 16 in #273: no evidence for changing it.

Design: one binary, two configs. Variants `base` and `cand` are both built from #273 head
`699e39a6a38f1437da2328ac8ab18f4574c518f7` (vph reports the same `build=4ad1dfb48ec83a2e` for
both). vph has no per-variant server config, so each round is two `vph run`s, one variant each:
`bt-rN-16` (base, default 16) and `bt-rN-32` (cand,
`--set benchmark.server.config.prefetch-batch-max-size=32`; results.json `CONFIG GET` confirms
32). Odd rounds 16 first, even rounds 32 first. Warm-up round `bt-w-16`/`bt-w-32` discarded. 10
rounds decided before the first (expected 0-4%, under mix-p1's ~4% MDE). No extension: no
HARNESS.md trigger fired (CoV fine; no target at >= +2% with p < 0.10). Spec `docs/specs/pv-cc.yaml`
unchanged (mix-p1, mix-p16, big-4k); mix-p16 is the control.

Run `pv-mtbt39b-1209-1444` (c7i.4xlarge server, c7i.8xlarge loadgen, us-west-2a). The first launch,
`pv-mtbt39-1209-1431`, died on a driver bug (empty bash array under `set -u`) before any round ran.

`verdict.py $(cat bt.files) --targets mix-p1,big-4k`: VERDICT: NEUTRAL. Drift: none.

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| big-4k* | totals | 10/10 | 213,234 | 213,860 | +0.29% | 0.912 | 0.031/0.025 | 0.710/0.708 | -0.3% | NEUTRAL | |tput| < 2.0% or p=0.912 >= 0.01 |
| mix-p1* | totals | 10/10 | 244,768 | 247,796 | +1.24% | 0.143 | 0.018/0.020 | 0.583/0.544 | -6.7% | NEUTRAL | |tput| < 2.0% or p=0.143 >= 0.01 |
| mix-p16 | totals | 10/10 | 1,236,816 | 1,235,704 | -0.09% | 0.971 | 0.040/0.012 | 1.454/1.449 | -0.3% | NEUTRAL | |tput| < 2.0% or p=0.971 >= 0.01 |

Per round, 32 vs 16 (same round):

| workload | r1 | r2 | r3 | r4 | r5 | r6 | r7 | r8 | r9 | r10 |
|---|---|---|---|---|---|---|---|---|---|---|
| mix-p1 | +0.5 | +3.0 | +3.3 | +0.1 | +1.4 | +3.3 | -2.5 | +2.3 | +2.9 | -1.0 |
| big-4k | +0.7 | +1.3 | -4.0 | -1.1 | +0.7 | -2.9 | +1.2 | -1.6 | +1.2 | +8.4 |
| mix-p16 | -2.3 | +0.2 | -0.3 | -0.7 | -0.9 | +7.3 | -0.9 | +3.8 | +1.2 | +7.5 |

mix-p1 is 8/10 rounds positive (inferred: a ~1% effect may exist; this design cannot resolve it).
Not profiled: no WIN.

Commands:

```
results/perf-mainthread-batch-tuning/driver39.sh pv-mtbt39b-1209-1444 699e39a6a38f1437da2328ac8ab18f4574c518f7
kit/bin/verdict.py $(cat bt.files) --targets mix-p1,big-4k
```

## Row 37: batch a pipelined client when its queue fits: LOSS

mix-p16 -3.6% (p=0.004, 10/10 rounds lower), mix-p1 flat. Branch `perf-mainthread-batch-pipelined`,
details in `results/perf-mainthread-batch-pipelined/README.md` on that branch.

## #273 crashes under CLIENT KILL (found here, not fixed)

`unit/fuzzer` crashes #273 (`699e39a6a`) 6/6 tries and upstream `c436cab4a` 0/6. `repro/repro.py`
(16 clients pipelining 4 GETs, 2 clients looping `CLIENT KILL TYPE normal SKIPME yes`, 20 s,
io-threads off) crashes #273 3/3 and upstream 0/3:

```
src/valkey-server --port 23210 --save '' &
python3 -I repro/repro.py 23210
```

SIGSEGV in `processCommand` at `server.c:4741` (`c->argv[0]`), from
`processPendingCommandAndInputBuffer` from `readQueryFromClient`; the crash report's current
client (last command `client|kill`) is already freed. Inferred: `batchClientRead`, or the
`processClientsCommandsBatch()` call #273 adds to `readQueryFromClient`, flushes the batch, a
batched `CLIENT KILL` frees the client being read, and the caller keeps using it. #273's own full
run did not hit it (the fuzzer is random).
