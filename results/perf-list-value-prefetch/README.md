# perf-list-value-prefetch: NEUTRAL

Hypothesis (HYPOTHESES.md rank 4): with io-threads, list push/pop get only the key prefetched.
Prefetching the quicklist struct, then the head/tail node, then its listpack, one step per batch
pass, overlaps three dependent misses and gains +3-6% on LPUSH/RPUSH.

Result: NEUTRAL. LPUSH +1.92% (p=0.052), RPUSH -0.04%, 10 v 10 at io-threads 4 and 200 connections.
The unrelated control SINTER moved +1.89% (p=0.043) on the same run, so the LPUSH delta is inside
the variant-to-variant offset.

## Change

Commit `1da0c4df0` on base `c436cab4af62d73be3b8ff4ddf8e13ca08a65788`, `src/memory_prefetch.c` only.
New state `PREFETCH_VALUE_LIST`: in `prefetchValue`, a quicklist list prefetches the `quicklist`
struct; the next pass prefetches `ql->head` and `ql->tail`; the next prefetches `head->entry`,
`tail->entry` and the tail listpack's last byte. A listpack-encoded list prefetches its listpack.

Head vs tail: both, not chosen per command. Rationale: no command-table or generator change,
covers LMOVE/BLPOP/LINDEX 0/-1 too; cost is 2-3 wasted lines per command. Head/tail nodes are
never compressed (compression starts at depth 1 from each end).

## A/B

Run `pv-lvp-1209-0840` (c7i.4xlarge server, c7i.8xlarge loadgen, us-west-2a, cluster placement),
benches `lvp-r1..r10`, alternating order. Spec `pv-dt-lvp.yaml` (here): `pv-dt.yaml` with
`io-threads 4`, workloads cut to lpush, rpush (added), lrange100, sinter, hset. 10 rounds were
planned up front because the expected win is below the ~7% lpush MDE at 5 trials.

lpush/rpush at `-c 200`: 50 connections did not saturate the main thread at io-threads 4. Base-only
check, bench `sat`: c50 398,526, c100 495,677, c200 512,846 ops/s. Controls stay at `-c 50`.

| workload | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | verdict |
|---|---|---|---|---|---|---|---|---|
| hset | 10/10 | 389,958 | 391,869 | +0.49% | 0.353 | 0.018/0.012 | 0.223/0.215 | NEUTRAL |
| lpush* | 10/10 | 522,791 | 532,819 | +1.92% | 0.052 | 0.043/0.018 | 0.531/0.459 | NEUTRAL |
| lrange100 | 10/10 | 206,524 | 203,453 | -1.49% | 0.218 | 0.039/0.032 | 0.311/0.311 | NEUTRAL |
| rpush* | 10/10 | 543,583 | 543,376 | -0.04% | 0.739 | 0.015/0.020 | 0.443/0.443 | NEUTRAL |
| sinter | 10/10 | 21,784 | 22,195 | +1.89% | 0.043 | 0.011/0.013 | 2.751/2.715 | NEUTRAL |

`VERDICT: NEUTRAL (targets: lpush, rpush)`. Drift: none. lrange100 also takes the new path (LRANGE
on a quicklist), so it is not a pure control. After 5 rounds sinter read +2.3% at p=0.008, a
false WIN on a workload the change cannot reach.

Commands:

```bash
vph up pv-dt-lvp.yaml --run-id pv-lvp-1209-0840
vph setup pv-dt-lvp.yaml --run-id pv-lvp-1209-0840 \
  --set build.variants.base.valkey.ref=c436cab4af62d73be3b8ff4ddf8e13ca08a65788 \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=1da0c4df0960e8048e5b7f23f1b2f2c316a3c2d8
vph run pv-dt-lvp-sat.yaml --run-id pv-lvp-1209-0840 --bench-id sat --set 'benchmark.variants=[base]'
kit/bin/ab.sh pv-lvp-1209-0840 pv-dt-lvp.yaml lvp 10
kit/bin/verdict.py <lvp-r1..r10 results.json> --targets lpush,rpush
```

Raw results: `~/perf-valkey/results/perf-list-value-prefetch/lvp-r*.results.json`,
`sat.results.json`, `lvp.verdict.md` on the desktop.

## Correctness

- `make`: no warnings.
- `./runtest --single unit/type/list --single unit/type/list-2 --single unit/type/list-3
  --single unit/io-threads --single unit/networking --io-threads`: all passed (315 ok).
- Same without `--io-threads` and without networking: all passed (305 ok).
- Desktop smoke (quick check only): io-threads 4, `list-compress-depth 1`, 50 clients of
  LPUSH/RPUSH/LPOP/RPOP/LRANGE on quicklist lists (64 B and 10 KB elements) and listpack lists:
  no crash, 2,289,510 prefetch entries over 495,123 batches.

## Profile (base and cand, 60 s lpush at -c 200, perf 30 s from 20 s in)

Same run, benches `prof-base`, `prof-cand`; files under
`~/perf-valkey/results/perf-list-value-prefetch/perf/pv-lvp-1209-0840/`. Main-thread self time:

| symbol | base | cand |
|---|---|---|
| memmove (lpInsertImpl shift) | 26.28% | 24.68% |
| lpFirst | 6.64% | - |
| quicklistPush | 4.16% | - |
| prefetchValueList | - | 3.23% |
| sz_index2size_lookup_impl (malloc_usable_size in lpInsertImpl) | 0.17% | 4.61% |

The prefetch removes the head-listpack misses, but the stall moves to the next dependent load:
`lpInsertImpl` calls `lp_malloc_size(lp)` (`src/listpack.c:906`) on every grow, a jemalloc
extent lookup that misses for 20,000 lists. Part of the miss also stays in `prefetchValueList`
itself (reading `ql->head` before the struct prefetch lands). Net main-thread time saved is about
3 points, and with io-threads 4 the main thread is not the only limit, so throughput barely moves.
lrange100: `lpSeek` 7.43% to 3.41%, memmove 26.1% to 32.5% (the copy is now the stall), no
throughput change.
