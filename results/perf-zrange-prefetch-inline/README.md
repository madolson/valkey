# zrange-prefetch-inline (HYPOTHESES.md row 52)

## Pre-registration (written before r1)

Run `pv-zrpi-1210-0359`. Base #277 head `6b4cbd814caf9edc6b5ec5c61160c270412ecda3`, cand
`003510bc337ba5987cde750f09329b8055d30688`, both from madolson/valkey. Spec `pv-zr.yaml` and fill
`fill_zr.py` copied unchanged from #277. One discarded warm-up round `zr-w`, then **10 rounds**
`zr-r1..r10` (expected +3-6%, under the ~5% MDE). Targets zrange100, zrange100ws,
zrangebyscore100; control smembers. Decided with verdict.py and paired.py. Profiles (cand, then
base) after the A/B, not in measured rounds.


**VERDICT: LOSS** (by rule, on the control). Targets are flat: zrange100 +0.86%, zrange100ws
-0.53%, zrangebyscore100 +0.86%, none significant (10 rounds). Control smembers -3.65%, 0/10
rounds, p=0.002 paired, on code the change does not touch. No PR.

## Change

`fbtreePrefetchAhead()` (one out-of-line call per item, recomputing leaf and position from the
iterator) replaced by a prefetch cursor (`fbtreePrefetchCursor` in `src/fbtree.h`): it keeps the
current leaf's `values` array, index and end. `fbtreePrefetchCursorStep` is static inline;
crossing a leaf calls `fbtreePrefetchCursorNextLeaf`, which also prefetches the leaf after the
new one. `ordered_index.h` exposes it as `OrderedIndexPrefetchCursor` (includes fbtree.h). The
three BTREE range loops in `src/t_zset.c` keep distance 16 and the same bounds.

## A/B (`pv-zrpi-1210-0359`, benches zr-w discarded, zr-r1..r10)

`kit/bin/verdict.py $(cat zr.files) --targets zrange100,zrange100ws,zrangebyscore100` (`zr.verdict.md`):

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 24,566 | 23,670 | -3.65% | 0.000 | 0.010/0.009 | 2.703/2.795 | +3.4% | LOSS | tput -3.6%, p=0.000 |
| zrange100* | ZRANGE z:__rand_int__ 0 99 | 10/10 | 117,006 | 118,016 | +0.86% | 0.529 | 0.021/0.036 | 0.747/0.747 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.529 >= 0.01 |
| zrange100ws* | ZRANGE z:__rand_int__ 0 99 WITHSCORES | 10/10 | 94,656 | 94,153 | -0.53% | 0.853 | 0.036/0.033 | 0.883/0.887 | +0.5% | NEUTRAL | |tput| < 2.0% or p=0.853 >= 0.01 |
| zrangebyscore100* | ZRANGEBYSCORE z:__rand_int__ 200 +inf LI | 10/10 | 96,596 | 97,425 | +0.86% | 0.315 | 0.026/0.030 | 0.899/0.887 | -1.3% | NEUTRAL | |tput| < 2.0% or p=0.315 >= 0.01 |

VERDICT: LOSS (targets: zrange100, zrange100ws, zrangebyscore100)

`kit/bin/paired.py` (`zr.paired.md`):

| workload | rounds | median ratio | cand>base | p (Wilcoxon) | verdict |
|---|---|---|---|---|---|
| smembers | 10 | -3.44% | 0/10 | 0.0020 | LOSS |
| zrange100 (target) | 10 | +0.56% | 5/10 | 0.7695 | NEUTRAL |
| zrange100ws (target) | 10 | -0.13% | 5/10 | 0.8457 | NEUTRAL |
| zrangebyscore100 (target) | 10 | +1.73% | 6/10 | 0.4922 | NEUTRAL |

paired verdict: LOSS

No extension (10 rounds pre-registered; HARNESS.md allows none past that here).

## Profile (zrange100, 60 s, perf 30 s from 20 s in, after the A/B)

`perf/pv-zrpi-1210-0359/prof-{base,cand}-zrange100.*`. Main thread self:

| symbol | base (#277) | cand |
|---|---|---|
| fbtreePrefetchAhead | 7.39% | - |
| fbtreePrefetchCursorNextLeaf / Step / Init | - | 1.61% / 1.34% / 1.18% |
| genericZrangebyrankCommand | 6.22% | 7.89% |
| memmove (element copy) | 21.75% | 20.54% |
| getSubtreeSize + fbtreeLength | 3.86% | 3.67% |
| IPC (perf stat) | 1.70 | 1.67 |

The prefetch work fell from 7.4% to 4.1% but about half of the saving reappears in the caller's
self time (inferred: the miss on `values[]` lines and item addresses moves, it does not go away).
Net under ~2% of main-thread time, below what this profile can resolve in throughput (MDE ~5%).
Step shows as its own frame through DWARF inline info; the local build has no call to it.

## Control

smembers -3.65% in 10/10 rounds. SMEMBERS on hashtable sets runs no zset or fbtree code. #277's
A/B saw the same control move +7.1% the other way (pv-zrfp-1210-0107). Inferred: code layout
shift between the two builds, not this change. HARNESS.md does not excuse a control LOSS, so the
verdict stands.

## Correctness

- `make`: no warnings.
- `make -C src test-unit` (GTEST_CFLAGS=-I/usr/local/include GTEST_LIBS="-L/usr/local/lib64 -lgtest -lgmock -lpthread"): 991/991 passed.
- `./runtest --clients 4 --baseport 23000 --single unit/type/zset`: 389 passed, 0 failed.

## Commands

```bash
RUN=pv-zrpi-1210-0359
./run.sh $RUN    # up, setup, zr-w, ab.sh zr 10, prof cand, prof base, collect, down
~/perf-valkey/kit/bin/verdict.py $(cat zr.files) --targets zrange100,zrange100ws,zrangebyscore100
~/perf-valkey/kit/bin/paired.py  $(cat zr.files) --targets zrange100,zrange100ws,zrangebyscore100
~/perf-valkey/kit/bin/prof_summary.py perf/$RUN/prof-cand-zrange100.folded.txt.gz
```

Spend: ~$2.70 (vph down), worst case $6.48; `vph cost` after: rolling 24h worst case $263.04 of $1000.

## New hypotheses (inferred from the profiles)

- `fbtreeNext`/`fbtreePrev` are still an out-of-line call per item (14 call sites in the local
  build); a same-leaf fast path inline would cut call overhead, but this run says per-item call
  overhead is worth <2% here. Low priority.
- `getSubtreeSize` + `fbtreeLength` 3.7-3.9% on ZRANGE 0 99: rank seek and length on every
  command (inferred from symbol names, callers not traced).
