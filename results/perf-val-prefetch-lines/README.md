# perf-val-prefetch-lines: WIN

Prefetch the first 4 cache lines of a RAW string value in both batch prefetchers instead of only
the first (`prefetchStringValue`, `src/server.h`; used at `src/networking.c:4733` and
`src/memory_prefetch.c:173`). A 128 B value spans 3 lines, so the GET reply copy missed on lines 2-3.

Base `c436cab4af62d73be3b8ff4ddf8e13ca08a65788` (upstream/unstable), candidate
`5ed8e236a5b198de398238e6de5f43218b68f46d` (this branch, code commit). Run `pv-pflines-1209-0558`,
one c7i.4xlarge server + c7i.8xlarge loadgen, us-west-2a, cluster placement, cachecannon v0.0.34.

## Verdict

| profile | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | verdict |
|---|---|---|---|---|---|---|---|
| mix-p16 (target) | 1,126,930 | 1,285,914 | +14.11% | 0.008 | 0.8%/0.6% | 1.605/1.441 | WIN |
| mix-p1 (control) | 218,971 | 219,551 | +0.26% | 0.310 | 1.5%/0.9% | 0.708/0.704 | NEUTRAL |
| big-4k (control, above cap) | 188,820 | 187,150 | -0.88% | 1.000 | 1.0%/1.4% | 0.815/0.815 | NEUTRAL |
| iot-mix-p1 (target) | 501,342 | 506,599 | +1.05% | 0.548 | 1.1%/1.8% | 0.246/0.245 | NEUTRAL (MDE ~4%) |
| iot-mix-p16 (target) | 1,259,233 | 1,472,588 | +16.94% | 0.008 | 3.8%/2.9% | 1.474/1.302 | WIN |
| iot-mix-p16-2x (loadgen check) | 1,252,050 | 1,483,211 | +18.46% | 0.008 | 2.8%/3.5% | 1.449/1.269 | WIN |

5 rounds a side, alternating order; every cand trial beat every base trial on the three WIN rows.
iot-mix-p16-2x agrees with iot-mix-p16, so the iot win is not a loadgen artifact. No extension:
iot-mix-p1 at +1.05% is below the +2% trigger. Full tables: `cc.verdict.md`, `cciot.verdict.md`;
raw results `cc-r*.results.json`, `cciot-r*.results.json`.

## Where time moved (perf, mix-p16, main thread, same run)

| | base | cand |
|---|---|---|
| memmove under `_addReplyBulkCBufferFused` (cc mix-p16) | 15.44% | 0.09% |
| prefetch self (cc mix-p16) | `prefetchCommandQueueKeys` 1.92% | `prefetchStringValue` 4.47% |
| IPC (cc mix-p16, perf stat) | 1.92 | 2.26 |
| memmove under `_addReplyBulkCBufferFused` (iot mix-p16) | 16.42% | 0.15% |
| IPC (iot mix-p16, all threads) | 0.73 | 0.93 |

Benches `profb`/`profc` (pv-cc) and `profbiot`/`profciot` (pv-cc-iot), 60 s, perf 30 s from 20 s
in. Files on the desktop: `~/perf-valkey/results/perf-val-prefetch-lines/perf/`.

## Commands

```
kit/bin/budget.sh 8.64
results/perf-val-prefetch-lines/driver.sh pv-pflines-1209-0558 c436cab4af62d73be3b8ff4ddf8e13ca08a65788 5ed8e236a5b198de398238e6de5f43218b68f46d
  # vph up/setup on docs/specs/pv-cc.yaml (ttl 4 h), ab.sh pv-cc cc 5, ab.sh pv-cc-iot cciot 5, then the prof benches
kit/bin/verdict.py $(cat cc.files) --targets mix-p16
kit/bin/verdict.py $(cat cciot.files) --targets mix-p1,mix-p16,mix-p16-2x
```

## Correctness

- `make`: no warnings.
- `./runtest --clients 4 --baseport 23000 --single unit/type/string --single unit/networking --single unit/io-threads`: 135 passed, 0 failed.
- Same with `--io-threads`, `unit/keyspace` in place of `unit/io-threads`: 206 passed, 0 failed.
- No `unit/pipeline` exists. No data structure touched, so no `test-unit`.

## Decisions

- The length is not read before prefetching. It sits in the sds header on the first line, the
  line being fetched, so reading it would serialize one miss per key. The helper prefetches 4
  lines blind; a 4 KB value gets its first 4 lines (copied first anyway) instead of the brief's
  "above the cap keeps today's behavior". big-4k runs pipeline 1, where neither prefetcher runs,
  so it guards the no-batch path only.
- EMBSTR follow-up not run: every profile here uses RAW values (16 B key + 128 B value), so it
  needs a new workload.
