# perf-embstr-value-prefetch: WIN

Stacks on perf-val-prefetch-lines (madolson/valkey#269). An EMBSTR object with an embedded key
holds header, key and value in one allocation of up to 128 B. With a 16 B key and an 80 B value
the value starts on the object's first line and ends on the second. Both batch prefetchers
skipped EMBSTR, so the GET reply copy missed on the second line. `prefetchStringValue`
(`src/server.h`) now prefetches, for EMBSTR, every line after the first that the value reaches
(one prefetch at 80 B); both call sites (`src/networking.c:4731`, `src/memory_prefetch.c:172`)
accept EMBSTR.

Base `dbd397114ab231510848473eab9faea1be067091` (perf-val-prefetch-lines head), candidate
`88162e892690848bdb2f46efb116f8ba940163e2` (this branch, code commit). cachecannon v0.0.34,
c7i.4xlarge server + c7i.8xlarge loadgen, us-west-2a, cluster placement.

## Verdict

10 rounds a side per run, decided before the first round (new workload, MDE unknown), after one
discarded warm-up round (`cc80-w`, `cciot80-w`). No extension.

| profile | run | base ops/s | cand ops/s | delta | p (MW) | paired median | cand>base | p (Wilcoxon) | CoV base/cand | p99 ms base/cand | verdict |
|---|---|---|---|---|---|---|---|---|---|---|---|
| mix-p16 (target) | pv-embpf-1209-1556 | 1,176,272 | 1,298,249 | +10.37% | <0.001 | +11.88% | 10/10 | 0.002 | 4.4%/4.1% | 1.552/1.429 | WIN |
| mix-p1 (control) | pv-embpf-1209-1556 | 226,549 | 227,565 | +0.45% | 0.796 | +0.48% | 6/10 | 0.32 | 3.6%/4.0% | 0.675/0.685 | NEUTRAL |
| big-4k (control) | pv-embpf-1209-1556 | 183,245 | 180,398 | -1.55% | 0.971 | -0.10% | 5/10 | 0.85 | 3.6%/4.0% | 0.843/0.849 | NEUTRAL |
| iot-mix-p16 (target) | pv-embpfiot-1209-1620 | 1,420,234 | 1,599,948 | +12.65% | <0.001 | +11.90% | 10/10 | 0.002 | 2.6%/2.2% | 1.331/1.204 | WIN |
| iot-mix-p16-2x (loadgen check) | pv-embpfiot-1209-1620 | 1,417,092 | 1,614,580 | +13.94% | <0.001 | +15.77% | 10/10 | 0.002 | 2.7%/2.8% | 1.294/1.171 | WIN |
| iot-mix-p1 (target) | pv-embpfiot-1209-1620 | 536,760 | 543,889 | +1.33% | 0.123 | +1.75% | 7/10 | 0.23 | 1.9%/1.4% | 0.240/0.238 | NEUTRAL |
| iot-big-4k (control) | pv-embpfiot-1209-1620 | 449,228 | 449,275 | +0.01% | 1.000 | -0.02% | 5/10 | 0.85 | 0.3%/0.3% | 0.344/0.347 | NEUTRAL |

verdict.py and paired.py both WIN on each run. Controls are flat (|paired| <= 0.1%, under half
the target's +11.9%). iot-mix-p16-2x agrees with iot-mix-p16, so the io-threads win is not a
loadgen limit. Full tables: `cc80.verdict.md`, `cc80.paired.md`, `cciot80.verdict.md`,
`cciot80.paired.md`; raw `cc80-r*.results.json`, `cciot80-r*.results.json` (`-w-r1` files are the
discarded warm-ups).

Host drift: on pv-embpf-1209-1556 both variants fell ~10% from round 6 on (base 1.24M to 1.12M,
cand 1.39M to 1.25M on mix-p16), which is why CoV is 4% against the 0.8% A/A. The per-round
ratio stayed +7.9% to +13.3% in every round.

## Workload

`pv-cc-80.yaml`, `pv-cc-iot-80.yaml`: copies of `docs/specs/pv-cc.yaml` / `pv-cc-iot.yaml` with
80 B values, 12,500,000 keys (from 7,812,500) and prefill_timeout 900 s; big-4k unchanged (RAW).
The iot copy adds big-4k as its control. Encoding checked on the server during the profile runs
(`prof0-mix-p16.encck.txt`, `prof1-mix-p16.encck.txt`): three random keys `embstr`, strlen 80.
Memory: ~126 B per key (used_memory 772 MB at 6.1 M keys, mid-prefill), so ~1.6 GB at
12.5 M keys (extrapolated), 15x the 105 MB LLC.

## Where time moved (perf, mix-p16, io-threads 1, main thread)

| | base (prof0) | cand (prof1) |
|---|---|---|
| memmove under `_addReplyBulkCBufferFused` | 12.84% | 0.11% |
| `_addReplyBulkCBufferFused` inclusive | 13.94% | 1.28% |
| `prefetchCommandQueueKeys` inclusive | 14.93% | 17.26% |
| IPC (perf stat) | 1.95 | 2.20 |

prof0 ran base alone before the A/B (the gate in the brief: the miss exists), prof1 cand alone
after it; 60 s, perf 30 s from 20 s in (prefill ends ~12 s in). Their throughputs (1.241M each)
are not comparable: they sit at opposite ends of the drift above. Files on the desktop:
`~/perf-valkey/results/perf-embstr-value-prefetch/perf/pv-embpf-1209-1556/`.

## Commands

```
kit/bin/budget.sh 8.64   # each run
results/perf-embstr-value-prefetch/driver.sh pv-embpf-1209-1556 dbd397114ab231510848473eab9faea1be067091 88162e892690848bdb2f46efb116f8ba940163e2
  # up/setup pv-cc-80.yaml (ttl 4 h), prof pv-cc-80-p16 prof0 base mix-p16, then via `next`:
  # ab pv-cc-80 cc80-w 1; ab pv-cc-80 cc80 10; prof pv-cc-80-p16 prof1 cand mix-p16; down
results/perf-embstr-value-prefetch/driver-iot.sh pv-embpfiot-1209-1620 <same SHAs>
  # ab pv-cc-iot-80 cciot80-w 1; ab pv-cc-iot-80 cciot80 10; down
kit/bin/verdict.py $(cat cc80.files) --targets mix-p16
kit/bin/paired.py  $(cat cc80.files) --targets mix-p16
kit/bin/verdict.py $(cat cciot80.files) --targets mix-p16,mix-p1,mix-p16-2x
kit/bin/paired.py  $(cat cciot80.files) --targets mix-p16,mix-p1,mix-p16-2x
```

## Correctness

- `make`: no warnings.
- `./runtest --clients 4 --baseport 23000 --single unit/type/string --single unit/type/incr`: 213 passed, 0 failed.
- Same plus `unit/networking`, with `--io-threads`: 223 passed, 0 failed.
- No data structure touched, so no `test-unit`.

## Decisions

- mix-p1 at io-threads 1 is judged as a control, not a target as the brief listed: with pipeline 1
  `prefetchCommandQueueKeys` never has more than one key and returns early, so the change cannot
  reach it. At io-threads 4 the io-threads prefetcher batches across clients, so iot-mix-p1 is a
  target there (NEUTRAL, +1.3%, under its ~4% MDE).
- The value length is read before prefetching. For EMBSTR it sits on the object's first line,
  already warm from the key compare, so the read costs no extra miss (unlike RAW, #269).
- io-threads 4 ran on a second host pair in parallel instead of after the first A/B, so both
  finished before the 21:00 UTC credential cutoff. Cross-run numbers are not compared.
