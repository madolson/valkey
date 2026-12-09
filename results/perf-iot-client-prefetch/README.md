# perf-iot-client-prefetch: INCONCLUSIVE

Base `c436cab4af62d73be3b8ff4ddf8e13ca08a65788` (upstream/unstable), candidate
`7294bfe73763a5fa20533ae06883a339151dce43` (branch `perf-iot-client-prefetch`).

## What the hypothesis was and what the code showed

Brief: `canParseCommand` is 9.6% self on the io-threads main thread (iot-mix-p16), presumed to be
the first read of client fields an io thread just wrote; prefetch them in `prefetchCommands`.

The code says otherwise. Before the batch runs, the main thread already reads the client lines
holding `argv`/`argc` (line 0), `cmd_queue`/`cmd` (1), `parsed_cmd`/`db` (2), `flag`/`io_read_state` (5)
and `read_flags`/`slot` (6) (`addCommandToBatchAndProcessIfFull`, `memory_prefetch.c:379`;
`processClientIOReadsDone`). Offsets from `offsetof` on this build. On the desktop (AMD EPYC
9R14, quick check), `perf annotate` of `processInputBuffer` puts 84.5% of its samples on one
instruction:

```
4fee63: movzbl 0x150(%rbx),%r12d     2.34%   c->flag byte 0 (blocked|unblocked)
4feea0: testw  $0x440,0x150(%rbx)            c->flag.close_after_reply || c->flag.close_asap
4feea9: jne ...                     84.51%
```

The one-byte load of the same line is cheap, so the line is in L1. The two-byte load straddles
flag byte 1 (`0x151`), which `call()` (`server.c:4241-4242`, `:4448-4449`: `andb $0x3f,0x151`,
`mov %al,0x151`) and `resetClient()` (`networking.c:3875`, `asking = 0`: `andb $0xfd,0x151`) have
just written with one-byte stores. A load that only partly overlaps a pending store cannot be
forwarded and waits for the store to commit: a store-forwarding stall, once per command. A prefetch
cannot help, so the prefetch variant was not run on EC2.

## Change

`canParseCommand` (`networking.c:4575`): test `close_after_reply` with the other byte-0 flags and
`close_asap` on its own. Codegen becomes `test $0xd0,%r12b` (byte 0, already loaded) and
`testb $0x4,0x151(%rbx)` (exact match with the pending byte store, forwardable). Same checks, same
result, order of side-effect-free checks only.

Desktop after the change: `processInputBuffer` falls from 2.28% to <1.1% of all samples; EC2
profile below.

## A/B (EC2, cachecannon, HARNESS.md rules)

Run 1 `pv-iotcp-1209-0606`: iot benches `cciot-r1..5` (mix-p1, mix-p16, mix-p16-2x) and `cciotb-r1..5`
(mix-p1, mix-p16, spec `pv-cc-iot-targets.yaml`), judged together (10 v 10); control `cc-r1..5`.

| workload | n | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | verdict |
|---|---|---|---|---|---|---|---|---|
| iot-mix-p1* | 10/10 | 519,674 | 528,571 | +1.71% | 0.315 | 0.043/0.037 | 0.241/0.239 | NEUTRAL |
| iot-mix-p16* | 10/10 | 1,327,338 | 1,337,097 | +0.74% | 0.280 | 0.142/0.121 | 1.396/1.367 | INCONCLUSIVE (CoV) |
| iot-mix-p16-2x | 5/5 | 1,204,050 | 1,268,803 | +5.38% | 0.841 | 0.093/0.131 | 1.794/1.417 | INCONCLUSIVE (CoV) |
| mix-p1 (control, io-threads 1) | 5/5 | 232,298 | 232,290 | -0.00% | 0.841 | 0.015/0.009 | 0.675/0.655 | NEUTRAL |

Run 1 was bimodal on iot-mix-p16 in both variants (about 1.0M or 1.33M ops/s per trial; rounds
1-3 mostly low, later rounds high), hence CoV 12-14%. In `cciotb-r1..5` cand beat base 5/5
(+1.2% to +7.5%); that subset is not judged alone. INCONCLUSIVE for noise, so one new A/B on fresh
hosts, decided after seeing those deltas (said here so the reader can weigh it).

Run 2 `pv-iotcp2-1209-0815`: `cciot-r1..10` (mix-p1, mix-p16, spec `pv-cc-iot-targets.yaml`),
control `cc-r1..5`. mix-p16-2x dropped for time; loadgen CPU in run 1 base iot-mix-p16 was
1.6% usr + 0.9% sys + 0.9% soft of 32 vCPUs (`loadgen-cpu.txt`; 46.7% iowait is cachecannon's
io_uring wait, inferred), so the loadgen is not the limit.

| workload | n | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | verdict |
|---|---|---|---|---|---|---|---|---|
| iot-mix-p1* | 10/10 | 497,173 | 496,870 | -0.06% | 0.796 | 0.024/0.023 | 0.247/0.246 | NEUTRAL |
| iot-mix-p16* | 10/10 | 1,249,991 | 1,285,621 | +2.85% | 0.218 | 0.058/0.065 | 1.490/1.445 | INCONCLUSIVE (p99 CoV 0.170) |
| mix-p1 (control, io-threads 1) | 5/5 | 217,264 | 218,867 | +0.74% | 0.421 | 0.010/0.005 | 0.679/0.675 | NEUTRAL |

Run 2 again climbs over time in both variants (base iot-mix-p16 1.13M in r1 to 1.25-1.35M from
r4); cand won 6 of 10 rounds. Both runs show slow early rounds on fresh hosts: a harness
observation, not specific to this change.

Overall: INCONCLUSIVE. Medians +0.7% (run 1) and +2.9% (run 2) on iot-mix-p16, both below its
~5% MDE (BASELINE.md); by throughput alone both are NEUTRAL (p 0.28, 0.22). iot-mix-p1 is
NEUTRAL in both. No PR.

## Profile (run 1, iot-mix-p16, 60 s, perf 30 s from 20 s in; `perf/`)

Main-thread self shares, base -> cand: `canParseCommand` 9.91% -> <0.1%; `processCommand`
1.10% -> 3.83%; `performEvictions` inclusive 1.65% -> 5.63%; `zmalloc_used_memory` 3.93% -> 6.17%
(`call()` 2.28% -> 3.97%, `getMaxmemoryState` 1.32% -> 1.80%). The stall is gone, but the main
thread spins with io-threads, so most of the freed time reappears in the next waits
(`zmalloc_used_memory` sums counters the io threads write) instead of as throughput. Profiling
bench throughput (one trial each, context only): base 1,328,981, cand 1,346,321 (+1.3%).

## Commands

```
run.sh pv-iotcp-1209-0606     # this directory; vph up/setup pv-cc-iot.yaml, ab.sh, srvperf.sh
run2.sh pv-iotcp2-1209-0815
verdict.py <run>/cciot-r*.results.json [<run>/cciotb-r*.results.json] --targets mix-p1,mix-p16
verdict.py <run>/cc-r*.results.json
```

Results copies: `pv-iotcp-1209-0606/`, `pv-iotcp2-1209-0815/` (results.json per round, verdict
tables `*.verdict.md`).

## Correctness

`make` clean (no warnings). `./runtest --clients 4 --baseport 23400 --single unit/networking
--single unit/io-threads --single unit/protocol --single unit/introspection --single
unit/obuf-limits --single unit/client-eviction`: 211 passed, 0 failed; same with `--io-threads`:
215 passed, 0 failed. clang-format-18 not installed on the desktop.

## Overlap

Open #5761 (spscQueue false sharing), #5816 (relaxed atomic stores), #5431 (io-thread parse hand-over)
do not touch these checks. #5273 edits the yielding-script line of `canParseCommand`
(`networking.c:4589`): textual neighbor only.
