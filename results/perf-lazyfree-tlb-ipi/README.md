# lazyfree-tlb-ipi (HYPOTHESES.md row 56): NEUTRAL at the profile gate

Base: valkey-io/valkey unstable `e0f56bca209b86899bb434ba7bdc18821fd050eb`. No code change, no A/B:
the brief's gate (main-thread TLB-shootdown share >= 3% on a realistic large-free workload) failed on
every workload, so no prototype was built. Rounds decided: none (gate only).

## Gate result

Run `pv-lti-gate2-1210-0805`, base only, c7i.4xlarge server, io-threads 1, 60 s per workload, perf
30 s at +20 s (`kit/bin/srvperf.sh`, `perf record -p <valkey-server pid>`, all its threads). Shares are
of main-thread (comm `valkey-server`) samples, from `ipi_share.py` (output in `ipi_share.out`).
"send" = stacks through `smp_call_function_many_cond`/`flush_tlb_mm_range`, "receive" =
`flush_tlb_func`/`sysvec_call_function*` in the main thread's interrupt context.

| workload | lazyfree | ops/s | p99 ms | main send | of which madvise | of which COW fault | main receive | bio_lazy_free share |
|---|---|---|---|---|---|---|---|---|
| set64k | defaults (all yes) | 23,639 | 3.71 | 0.00% | 0.00% | 0.00% | 0.00% | 0% |
| set64k | server-del, user-del no | 23,645 | 3.58 | 0.00% | 0.00% | 0.00% | 0.00% | 0% |
| hdel1m | defaults | 807 | 63.5 | 0.47% | 0.19% | 0.27% | 0.01% | 21.4% |
| hdel1m | server-del, user-del no | 791 | 64.4 | 0.27% | 0.17% | 0.10% | 0.00% | 0% |
| hunlink1m | defaults | 805 | 63.5 | 0.47% | 0.21% | 0.25% | 0.00% | 21.5% |
| hunlink1m | server-del, user-del no | 797 | 64.5 | 0.55% | 0.21% | 0.34% | 0.00% | 21.7% |
| (reference) SUNIONSTORE, pv-scc-1210-0103 base | defaults | - | - | 8.62% | 2.55% | 6.07% | 0.00% | 17.6% |

Workloads (`pv-lti-gate.yaml`, valkey-benchmark, 50 conns, 4 threads, pipeline 1):
- set64k: `SET k:__rand_int__ __data__`, `-d 65536 -r 20000` (20k keys x 64 KB, overwrite after ~1 s).
- hdel1m / hunlink1m: `EVAL` that builds a 4000-field x 256 B hash (1.45 MB `MEMORY USAGE`,
  hashtable encoding) in 20 HSETs, then DEL / UNLINK it; `-r 20000` keys.

## Why the hypothesis does not hold

- Nothing on the free path purges. Across all threads, set64k has 0.00% in madvise and munmap; the
  hash workloads 0.40-0.53%, none of it under free. `jemalloc-bg-thread` is on by default
  (`config.c:3500`), so decay purging is off the main thread, and the jemalloc background thread
  shows no samples in any 30 s capture. A 64 KB string's lazyfree effort is 1
  (`lazyfree.c:138`, threshold 64 at `lazyfree.c:193`), so overwrite frees it inline regardless of config.
- Every main-thread madvise in every capture, including SUNIONSTORE's 2.55%, is `je_calloc` called
  from hashtable `resize` (`hashtable.c:799`, `zcalloc(alloc_size)` of the new bucket array). jemalloc
  zeroes a reused dirty extent with `pages_purge_forced` (MADV_DONTNEED, `deps/jemalloc/src/ehooks.c:231`,
  via `extent_commit_zero`), which shoots down the TLB. The first read of each bucket then maps the
  zero page and the first write COWs it (`wp_page_copy` -> `ptep_clear_flush` -> `flush_tlb_mm_range`),
  a second IPI per page: SUNIONSTORE's 6.07% "COW fault" is under `hashtableFindPositionForInsert`
  and `rehashStepExpand`, both touching the new table.
- So SUNIONSTORE's 8.3% is an allocation-zeroing cost specific to building large hashtables over and
  over, not a lazyfree or purge cost. Decay/background-thread knobs do not reach it.

## New hypothesis (for HYPOTHESES.md)

**hashtable-resize-no-calloc**: allocate large bucket arrays in `hashtable.c:799` with `zmalloc` +
`memset` instead of `zcalloc`. On a reused dirty extent the memset writes resident pages: no
MADV_DONTNEED, no zero-page read fault, no COW fault, no IPIs. Evidence: SUNIONSTORE base 8.62% of
main-thread samples in TLB shootdown, all from the resize zcalloc (`ipi_share.out`). Risk: on a
fresh (never-touched) extent, memset faults every page in at resize time instead of lazily, and
calloc of fresh mmap memory is free today (inferred: jemalloc tracks `edata_zeroed` and skips zeroing then, `extent.c:1309`), so a
blanket memset may lose on growth from empty. Realistic reach is small: hdel1m/hunlink1m (which
resize too) show 0.2-0.5%. Targets: SUNIONSTORE/SINTERSTORE overwrite, keyspace growth. Expected
win: up to ~8% on SUNIONSTORE overwrite, ~0 elsewhere.

## Commands

```bash
. ~/perf-valkey/kit/env.sh
kit/bin/budget.sh 4.32
results/perf-lazyfree-tlb-ipi/run-gate.sh pv-lti-gate2-1210-0805       # bench gate (defaults)
results/perf-lazyfree-tlb-ipi/run-gate-sync.sh pv-lti-gate2-1210-0805  # bench gate-sync2 (lazy server/user-del "no")
python3 results/perf-lazyfree-tlb-ipi/ipi_share.py results/perf-lazyfree-tlb-ipi/perf/pv-lti-gate2-1210-0805/*.folded.txt.gz
```

Problems: `pv-lti-gate-1210-0802` died on a `set -u` empty-array bug in run-gate.sh before any bench
($0.07). In `pv-lti-gate2-1210-0805`, bench `gate-sync` did not start the server: unquoted `no` in
`--set` became a YAML bool. I killed the driver by PID (no trap) and ran `gate-sync2` with `"no"` on
the same hosts via run-gate-sync.sh; its trap downed the run.

Correctness: no code change, so no tests run (base build `make` clean, 0 warnings, desktop).

Files: `pv-lti-gate2-1210-0805/{gate,gate-sync2}.results.json`, `perf/pv-lti-gate2-1210-0805/`
(`gate-*`, `gate-sync2-*`: svg, folded, report, threads, stat).
