# perf-string-alloc-known-size: WIN

HYPOTHESES.md row 60. `ztrymalloc_usable_internal` and `ztrycalloc_usable_internal`
(`src/zmalloc.c`) take the usable size of a new allocation from `je_nallocx(size, 0)` (size class
arithmetic) instead of `malloc_usable_size` (rtree lookup on the pointer's page). Non-jemalloc
builds are unchanged; the cache-aligned path (`zmallocIsCacheAlignedAllocation`) exists only
without `HAVE_MALLOC_SIZE`, so it is untouched. `-DDEBUG_ZMALLOC_USABLE` asserts nallocx equals
`malloc_usable_size` on every allocation.

| variant | SHA | branch |
|---|---|---|
| base | `d7c7f0a3c2e982d61378e2bcb36f912c79b45104` | perf-embstr-value-prefetch (#275) |
| cand-ab | `c528259625deeb6394ea33df446676d1276edd9b` | perf-string-alloc-known-size (this commit on row 46's `fa8e654`) |
| cand-b | `bcbd114792a4c70ef384c20ff2b63138bdb5ab30` | perf-string-alloc-known-size-b (cherry-pick on base) |

cachecannon v0.0.34, c7i.4xlarge server + c7i.8xlarge loadgen, us-west-2a, cluster placement,
io-threads 1, 80 B values over 12.5M keys. Pre-registration: `PLAN.md` (10 rounds after one discarded
warm-up, decided before r1; mix-p1 dropped for time, reason there). Each candidate ran on its own
host pair against base; cross-run numbers do not compare.

## Verdict

**cand-ab: WIN** (verdict.py WIN, paired.py WIN). Run `pv-saks-ab-1210-0532`, benches `saksab-r1..r10`.

| workload | base ops/s | cand ops/s | delta | p (MW) | paired median | cand>base | p (Wilcoxon) | CoV base/cand | p99 ms base/cand | verdict |
|---|---|---|---|---|---|---|---|---|---|---|
| mix50-p16 (target) | 1,076,347 | 1,149,879 | +6.83% | 0.000 | +6.38% | 10/10 | 0.0020 | 0.8%/0.6% | 1.634/1.540 | WIN |
| mix-p16 (target) | 1,234,043 | 1,256,858 | +1.85% | 0.000 | +1.95% | 10/10 | 0.0020 | 0.4%/0.5% | 1.454/1.425 | NEUTRAL (< 2%) |
| big-4k (control) | 177,213 | 178,977 | +1.00% | 0.123 | +0.93% | 6/10 | 0.1309 | 2.0%/1.4% | 0.843/0.829 | NEUTRAL |

Control rule: big-4k paired +0.93% is under half the target's +6.38%.

**cand-b: NEUTRAL.** Run `pv-saks-b-1210-0532`, benches `saksb-r1..r10`.

| workload | base ops/s | cand ops/s | delta | p (MW) | paired median | cand>base | p (Wilcoxon) | CoV base/cand | verdict |
|---|---|---|---|---|---|---|---|---|---|
| mix50-p16 (target) | 1,208,344 | 1,204,266 | -0.34% | 0.218 | -0.44% | 2/10 | 0.1602 | 0.7%/0.7% | NEUTRAL |
| mix-p16 (target) | 1,373,086 | 1,371,013 | -0.15% | 0.631 | -0.32% | 4/10 | 0.7695 | 0.4%/0.8% | NEUTRAL |
| big-4k (control) | 188,618 | 189,996 | +0.73% | 0.315 | +0.96% | 6/10 | 0.4316 | 1.4%/1.7% | NEUTRAL |

Row 46 alone (`fa8e654` vs the same base, pv-sfks-1210-0102) was also NEUTRAL (mix50-p16 -0.8%). Each
half alone is flat; together they gain +6.8%. Tables: `saksab.verdict.md`, `saksab.paired.md`,
`saksb.verdict.md`, `saksb.paired.md`; raw `saks*-r*.results.json`.

## Why (perf, main thread, 60 s bench after the A/B, perf 30 s from 20 s in)

`perf/pv-saks-ab-1210-0532/`, `perf/pv-saks-b-1210-0532/`, `kit/bin/prof_callers.py <file> arena_salloc 6`:

| | base mix-p16 | cand-ab mix-p16 | cand-b mix-p16 | base mix50-p16 | cand-ab mix50-p16 | cand-b mix50-p16 |
|---|---|---|---|---|---|---|
| `arena_salloc` under `dbSetValue` free | 2.92% | 0 | 3.17% | 7.47% | 0 | 7.86% |
| `arena_salloc` under `createEmbeddedStringObject...` | 1.06% | 0 | 0 | 1.16% | 0 | 0 |
| `je_nallocx` (all callers) | - | 0.67% | 0.61% | - | 0.64% | 0.64% |
| `sz_index2size_lookup_impl` self | 3.91% | 0 | 3.72% | 8.41% | 0 | 8.11% |
| IPC | 2.23 | 2.30 | 2.20 | 2.20 | 2.35 | 2.17 |

The miss did not move again. With both sides skipping the lookup, nothing touches the page's
rtree leaf on the SET path; tcache flush stacks are 11 samples in cand-ab mix50-p16 (3 in base).
With only (b), the free side's lookup takes the whole miss (7.86%), as with only (a) the malloc side
took it in row 46. That is the tcache LIFO effect: the pointer freed by one SET comes back to the next
SET's malloc, so whichever side looks up first pays the miss and the other hits (inferred from
profiles; c7i perf has no cache events). The `sz_index2size_lookup_impl` self time in base is where
the isalloc load's stall lands.

## Correctness

- `make`: no warnings (normal build and with `SERVER_CFLAGS=-DDEBUG_ZMALLOC_USABLE`).
- Built with `-DDEBUG_ZMALLOC_USABLE` (nallocx == malloc_usable_size asserted on every
  zmalloc/zcalloc): `./runtest --clients 4 --baseport 23000 --portcount 200 --single unit/type/string
  --single unit/type/incr --single unit/expire --single unit/maxmemory --single unit/info --single
  unit/memefficiency`: 411 passed, 0 failed (memefficiency includes the active defrag tests).
- `make -C src test-unit SERVER_CFLAGS=-DDEBUG_ZMALLOC_USABLE GTEST_CFLAGS=-I/usr/local/include
  GTEST_LIBS="-L/usr/local/lib64 -lgmock -lgtest -lpthread"`: 990/990 passed.
- Desktop quick check (not a decision, `desktop-quickcheck.txt`): `valkey-benchmark -t set -d 80 -P 16`
  leaves `je_malloc_usable_size` only under `freeClientArgv`.

## Commands

```bash
. ~/perf-valkey/kit/env.sh
~/perf-valkey/kit/bin/budget.sh 15.12   # OK: own $143.56 + $15.12 of $400
./driver.sh pv-saks-ab-1210-0532 d7c7f0a3c2e982d61378e2bcb36f912c79b45104 c528259625deeb6394ea33df446676d1276edd9b ab
./driver.sh pv-saks-b-1210-0532  d7c7f0a3c2e982d61378e2bcb36f912c79b45104 bcbd114792a4c70ef384c20ff2b63138bdb5ab30 b
# next-ab: ab pv-cc-80-saks saksab-w 1; ab pv-cc-80-saks saksab 10; prof ... prof-ab-cand cand; prof ... prof-ab-base base; down
# next-b:  ab pv-cc-80-saks saksb-w 1;  ab pv-cc-80-saks saksb 10;  prof ... prof-b-cand cand; down
~/perf-valkey/kit/bin/verdict.py $(cat saksab.files) --targets mix-p16,mix50-p16
~/perf-valkey/kit/bin/paired.py  $(cat saksab.files) --targets mix-p16,mix50-p16
```

Spend: pv-saks-ab-1210-0532 $5.19, pv-saks-b-1210-0532 $4.91 (`vph cost`).
