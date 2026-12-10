# perf-string-free-known-size: NEUTRAL

HYPOTHESES.md row 46, part (a). Stacks on perf-embstr-value-prefetch (madolson/valkey#275).
`decrRefCount` (`src/object.c:787`) frees an EMBSTR object with `zfree_with_size`, deriving the
size from the embedded value: `(val - o) + sdsalloc(val) + 1`, where
`createEmbeddedStringObjectWithKeyAndExpire` set the sds8 alloc field to the rest of the usable
allocation. That skips jemalloc's `malloc_usable_size` (rtree lookup) on the cold old value in
`dbSetValue`. A `debugServerAssert` checks the derived size against `zmalloc_usable_size`.

Base `d7c7f0a3c2e982d61378e2bcb36f912c79b45104` (perf-embstr-value-prefetch head), candidate
`fa8e654062c5a84d10b9efcf0ca1a277e6e993a6` (this branch, code commit). cachecannon v0.0.34,
c7i.4xlarge server + c7i.8xlarge loadgen, us-west-2a, cluster placement, io-threads 1.

## Verdict

10 rounds a side, decided before the first round (expected +2-4% against mix-p16's ~2% MDE),
after one discarded warm-up round (`sfks-w`). No extension: no trigger fired.

| workload | base ops/s | cand ops/s | delta | p (MW) | paired median | cand>base | p (Wilcoxon) | CoV base/cand | p99 ms base/cand | verdict |
|---|---|---|---|---|---|---|---|---|---|---|
| mix-p16 (target) | 1,204,839 | 1,194,699 | -0.84% | 0.035 | -0.90% | 2/10 | 0.027 | 0.9%/0.9% | 1.638/1.662 | NEUTRAL |
| mix50-p16 (target) | 1,059,387 | 1,050,534 | -0.84% | 0.035 | -0.55% | 1/10 | 0.049 | 0.7%/1.2% | 1.871/1.892 | NEUTRAL |
| mix-p1 (target) | 209,396 | 211,896 | +1.19% | 0.481 | +1.20% | 7/10 | 0.375 | 2.0%/1.9% | 0.749/0.741 | NEUTRAL |
| big-4k (control) | 167,119 | 167,353 | +0.14% | 1.000 | +0.50% | 6/10 | 1.000 | 1.5%/1.9% | 0.931/0.931 | NEUTRAL |

verdict.py NEUTRAL, paired.py NEUTRAL. Run `pv-sfks-1210-0102`, benches `sfks-r1..r10`
(`sfks-w-r1` is the warm-up). Tables: `sfks.verdict.md`, `sfks.paired.md`; raw
`sfks-r*.results.json`. CoV is ~1%, so a +2% effect would have shown; the pipelined targets lean
slightly negative (not significant at 0.01).

## Why: the miss moved to the allocation

perf, main thread, 60 s bench per variant after the A/B, perf 30 s from 20 s in
(`perf/pv-sfks-1210-0102/`, `kit/bin/prof_callers.py <file> arena_salloc 6`):

| `arena_salloc` caller | base mix-p16 | cand mix-p16 | base mix50-p16 | cand mix50-p16 |
|---|---|---|---|---|
| `valkey_free` under `dbSetValue` (old value) | 3.52% | 0 | 8.48% | 0 |
| `zmalloc_usable` under `createEmbeddedStringObjectWithKeyAndExpire` | 0.93% | 4.54% | 1.11% | 9.47% |
| total | 5.46% | 5.02% | 10.51% | 10.01% |
| IPC (perf stat) | 2.17 | 2.14 | 2.12 | 2.10 |

The cost is the rtree leaf miss for the object's page, not the call. jemalloc's tcache is LIFO:
the next SET's `malloc` gets back the pointer the previous SET freed, and `zmalloc_usable` then
calls `malloc_usable_size` on it. In base the free-side lookup had already pulled that page's
rtree entry into cache; in cand the allocation-side lookup takes the miss instead (inferred from
the profile shift and tcache order, not measured with cache events: c7i perf has none).
Removing the lookup only pays if both sides skip it: part (b) of the brief (usable size from
the size class after malloc, `je_nallocx`), stacked on this commit. Not run: a second 3 h A/B
does not fit this agent's timebox.

## Correctness

- `make`: no warnings.
- Normal build: `./runtest --clients 4 --baseport 23000 --portcount 100 --single unit/type/string
  --single unit/type/incr --single unit/expire --single unit/maxmemory --single unit/info`:
  all passed (365 ok). Tests run with `enable-debug-assert yes` (`tests/assets/default.conf`),
  so the derived-size assert ran on every EMBSTR free.
- `make SANITIZER=address`, same five suites, baseport 23100: all passed (363 ok). The ASan
  binary from GCC 7.3 segfaults at load in the `string2ll` ifunc resolver (`src/util.c:648`),
  independent of this change; clang 11 and gcc10 have no ASan runtime on the desktop. The ASan
  tree was built with a local, uncommitted `src/config.h` tweak: `HAVE_IFUNC 0` when
  `__SANITIZE_ADDRESS__`. ASan uses libc malloc, so the assert also covered the non-jemalloc
  path.
- `make -C src test-unit` not run: no data structure touched.
- Desktop quick check (not a decision): with the assert off, perf on `valkey-benchmark -t set -d
  80 -r 1000000 -P 16` showed no `malloc_usable_size` under `dbSetValue` (0 of 3930 samples).

## Commands

```bash
. ~/perf-valkey/kit/env.sh
~/perf-valkey/kit/bin/budget.sh 8.64      # OK: own $107.41 + $8.64 of $400
RUN=pv-sfks-1210-0102
./driver.sh $RUN d7c7f0a3c2e982d61378e2bcb36f912c79b45104 fa8e654062c5a84d10b9efcf0ca1a277e6e993a6
# driver queue (next): ab pv-cc-80-sfks sfks-w 1; ab pv-cc-80-sfks sfks 10;
#   prof pv-cc-80-sfks-prof prof-base base mix-p16,mix50-p16; prof ... prof-cand cand ...; down
~/perf-valkey/kit/bin/verdict.py $(cat sfks.files) --targets mix-p16,mix-p1,mix50-p16
~/perf-valkey/kit/bin/paired.py $(cat sfks.files) --targets mix-p16,mix-p1,mix50-p16
```

`pv-cc-80-sfks.yaml`: `perf-embstr-value-prefetch/pv-cc-80.yaml` (80 B EMBSTR values, 12.5 M keys)
plus `mix50-p16` (GET 50% / SET 50%, pipeline 16). `pv-cc-80-sfks-prof.yaml`: mix-p16 and
mix50-p16 only, for the profiles. Spend: `vph cost` $7.28 for the run (worst case $8.65).
