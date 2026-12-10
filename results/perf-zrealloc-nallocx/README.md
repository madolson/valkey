# perf-zrealloc-nallocx: NEUTRAL (profile gate)

HYPOTHESES.md row 69. Stopped at the brief's profile gate, so there was no A/B. The rtree lookups
under `zrealloc*` cost 0.01% of the main thread on append-p16 and 0.00% on set16k. The stop
threshold was 3%.

| variant | SHA | branch |
|---|---|---|
| base | `f008f2f065303a7a29f07925bb74193a069289af` | perf-string-alloc-known-size head (#281) |
| cand | `441f52efc1e8346606698c5290a7d0e22decad69` | perf-zrealloc-nallocx |

## Change

`ztryrealloc_usable_internal` (`src/zmalloc.c`) takes the new usable size from `zmalloc_new_size(newptr, size)`
(`je_nallocx`, asserted under `-DDEBUG_ZMALLOC_USABLE`) instead of `zmalloc_size(newptr)`.
jemalloc's `do_rallocx` asserts `usize == isalloc(p)` with `usize = sz_s2u(size)`
(`deps/jemalloc/src/jemalloc.c:3519-3540`), so the value is exact.

The old-pointer lookup stays. The brief suggested having callers pass the old size, but that
saves nothing: `je_realloc` does its own `emap_alloc_ctx_lookup` on the old pointer
(`deps/jemalloc/src/jemalloc.c:3519`). There is no sized realloc in jemalloc 5.3, so dropping
`zmalloc_size(ptr)` only moves the miss into `je_realloc`. Inferred from the code, not measured.

## Gate profile (EC2, base only)

Run `pv-zrn-1210-1028`, bench `prof-base`: 60 s per workload, perf for 30 s starting 20 s in
(`srvperf.sh`). Files are in `perf/pv-zrn-1210-1028/prof-base-*` and `prof-base.results.json`. Spec
`pv-cc-zrn-prof.yaml`. Shares are of main-thread samples. "Lookup" means any `malloc_usable_size`,
`arena_salloc` or `sz_index2size*` frame.

| workload | ops/s | `zrealloc*` inclusive | lookup under `zrealloc*` | lookup anywhere |
|---|---|---|---|---|
| append-p16 (valkey-benchmark, 32 B APPEND onto 10k keys, P16) | 1,160,857 | 2.15% | 0.01% | 0.52% |
| set16k (cachecannon, 16 KB values, 10k keys, P1) | 23,570 SET + 94,325 GET | 0.02% | 0.00% | 0.11% |
| mix-p16 (row 60 cand-ab profile, `pv-saks-ab-1210-0532`) | - | 0.09% | 0.013% | - |

- append-p16: 2.06% of the 2.15% is jemalloc's own `do_rallocx` under `sdsMakeRoomFor`
  (extent growth and copy as values grow). sds greedy growth keeps reallocs rare, and the
  post-realloc lookup hits a leaf that `je_realloc` just touched.
- set16k: cachecannon `commands: {set: 100}` still issued GETs, 80% of ops, so the SET share is
  diluted. That doesn't change the outcome. All of `zrealloc*` is 0.02%, and scaling it 5x for a
  SET-only run would leave it near 0.1%. The 16 KB requests grow the query buffer through
  `readToQueryBuf`, not through realloc. The time goes to kernel copies (`rep_movs_alternative`
  21.6%).

## Correctness

- `make`: no warnings, in both the normal build and `SERVER_CFLAGS=-DDEBUG_ZMALLOC_USABLE`.
- Debug build: `./runtest --clients 4 --baseport 23800 --portcount 200 --single unit/type/string --single unit/type/incr --single unit/info --single unit/memefficiency --single unit/querybuf --single unit/maxmemory`
  printed "All tests passed without errors" (328 `[ok]`, 0 err). Log: `tcl-tests.log`.
- `make -C src test-unit SERVER_CFLAGS=-DDEBUG_ZMALLOC_USABLE GTEST_CFLAGS=-I/usr/local/include GTEST_LIBS="-L/usr/local/lib64 -lgmock -lgtest -lpthread"`:
  990 tests, all passed.
- used_memory (desktop): a fixed command file (300k APPEND of 16-64 B onto 10k keys, 20k SETRANGE,
  3k SET of 16 KB, 5k RPUSH, seed 42) piped into each build. `used_memory_dataset` is 101,614,104
  on both. `used_memory` runs 103,136,832 to 103,138,792 for both builds, and base varies by the
  same amount from run to run (client overhead). File: `used_memory.txt`.

## Commands

```bash
. ~/perf-valkey/kit/env.sh
~/perf-valkey/kit/bin/budget.sh 8.64   # OK: own(pv-*) $149.84 + $8.64 of $400
echo "prof pv-cc-zrn-prof prof-base base append-p16,set16k" > next-z
./driver.sh pv-zrn-1210-1028 f008f2f065303a7a29f07925bb74193a069289af 441f52efc1e8346606698c5290a7d0e22decad69 z
echo down > next-z    # after the gate failed
```

`pv-zrn-1210-1027` was aborted before setup because the base and cand arguments were swapped
($0.03).

The A/B spec `pv-cc-zrn.yaml` (append-p16, set16k targets; mix-p16, big-4k controls, 10 rounds
planned) was written but never run.
