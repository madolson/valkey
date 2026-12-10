# zinter-no-alloc-on-prefetch (HYPOTHESES.md row 78)

**VERDICT: WIN.** #284's change rebased onto #283: ZUNION 2 +4.1% (paired +4.07%, 9/10, p=0.0039),
ZDIFF 2 +2.25% (Mann-Whitney p=0.001; paired +2.31%, 9/10, p=0.065). ZINTER 2 -0.9% (2/10, MW
p=0.005, paired p=0.020) and ZINTERSTORE 2 -0.5% are NEUTRAL by rule: on top of #283's prefetch and
batch, the ZINTER gain #284 measured on #280 (+2.0%) is gone. Controls smembers -1.0%, zrange100
-0.1% flat; paired control rule holds (0.55% < half of 4.07%). No LOSS, so Layout replication does
not apply.

Branch `perf-zinter-no-alloc-on-prefetch`, stacked on `perf-zsetop-btree-prefetch-v2` (#283).
Base `1e1c39446b31d43099dd5817887fd133ffab970c` (#283 head; code `e1a4324d1`), cand
`416e59764ac3b93b8c8bd4938823c3381e9b5625` (code commit). Replaces #284's code on this stack.

## Pre-registration (written 2026-12-10 12:01 UTC, before zl-w)

Run `pv-zinap-1210-1201`. Base `1e1c39446b31d43099dd5817887fd133ffab970c` (#283 head,
`perf-zsetop-btree-prefetch-v2`), cand `416e59764ac3b93b8c8bd4938823c3381e9b5625` (#284's
change rebased onto #283). Plain builds. Spec `pv-zl.yaml` = #284's spec unchanged, fill
`fill_zr.py` unchanged. Targets zinter2, zinterstore2, zunion2, zdiff2; controls smembers,
zrange100.

10 rounds (brief; expected zinter2 win ~2%, under its MDE), one discarded warm-up round `zl-w`,
no extension, no second A/B. Decision by verdict.py and paired.py with HARNESS.md "Layout
replication". Profiles (base and cand, zinter2/zunion2/zdiff2) run after the A/B on the same hosts.
If the layout-replication trigger fires, the replication cannot finish before the 15:00 UTC
credential cutoff for this stage: the result is then INCONCLUSIVE with the replication as the ask.

Path check before the A/B (desktop, gdb breakpoint on `sdswrite` during ZINTER on two BTREE
zsets): hit in `zuiSdsFromValue` <- `zuiFindBatch` <- `zunionInterDiffGenericCommand`, buf
inside the stack `vals[]` batch, bufsize 64.

## Change

`src/t_zset.c`, same diff as #284 (`22e6eb1e2`): `zuiSdsFromValue` writes the lookup sds into
`zsetopval._buf` (32 to 64 B) with `sdswrite` when it fits (members up to 60 B, integers always),
else `sdsnewlen` as before; ZINTER, ZUNION and ZDIFF algorithms 1 and 2 build result items from that
sds instead of `zuiNewSdsFromValue` + `sdsfree`. One conflict: #283 moved the ZINTER result insert
into the batch loop (`vals[i]`), where the same replacement applies.

Batch safety (brief's "Watch"): `vals[ZINTER_FIND_BATCH_SIZE]` entries are filled in place by
`zuiNext(&src[0], &vals[count])`; no `zsetopval` is copied by struct assignment anywhere in
`t_zset.c` (`grep -n "= zval\|= vals\|zsetopval [a-z]* *= "`: none). Each `ele` points into its own
`_buf`, used by `zuiFindBatch` as a lookup key and by the result insert, both before the next
`zuiNext` on that entry. The batch is 16 x 32 B = 512 B more stack.

## A/B

Spec `pv-zl.yaml` (#284's, unchanged; fill `fill_zr.py`: 10000 BTREE zsets x 600 members of 26 B,
4000 hashtable sets x 1000). Run `pv-zinap-1210-1201`, warm-up `zl-w` discarded, rounds
`zl-r1..r10`, alternating order.

```
. ~/perf-valkey/kit/env.sh
~/perf-valkey/kit/bin/budget.sh 6.48
./run.sh pv-zinap-1210-1201          # up, setup (base/cand SHAs above), zl-w, ab.sh 10 rounds, profiles, down
~/perf-valkey/kit/bin/verdict.py $(cat zl.files) --targets zinter2,zinterstore2,zunion2,zdiff2
~/perf-valkey/kit/bin/paired.py  $(cat zl.files) --targets zinter2,zinterstore2,zunion2,zdiff2
```

verdict.py (`zl.verdict.md`; hosts c7i.4xlarge server, c7i.8xlarge loadgen, ami-024353d98924e8cab,
kernel 6.18.65-133.194; drift: none):

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 21,211 | 21,000 | -0.99% | 0.089 | 0.024/0.011 | 3.131/3.171 | +1.3% | NEUTRAL | |tput| < 2.0% or p=0.089 >= 0.01 |
| zdiff2* | ZDIFF 2 z:__rand_int__ z:__rand_int__ | 10/10 | 5,476 | 5,599 | +2.25% | 0.001 | 0.019/0.006 | 9.439/9.259 | -1.9% | WIN | tput +2.2%, p=0.001 |
| zinter2* | ZINTER 2 z:__rand_int__ z:__rand_int__ | 10/10 | 18,819 | 18,653 | -0.88% | 0.005 | 0.007/0.005 | 3.011/3.051 | +1.3% | NEUTRAL | |tput| < 2.0% or p=0.005 >= 0.01 |
| zinterstore2* | ZINTERSTORE zdst 2 z:__rand_int__ z:__ra | 10/10 | 18,720 | 18,635 | -0.45% | 0.075 | 0.010/0.009 | 3.019/3.035 | +0.5% | NEUTRAL | |tput| < 2.0% or p=0.075 >= 0.01 |
| zrange100 | ZRANGE z:__rand_int__ 0 99 | 10/10 | 96,845 | 96,727 | -0.12% | 0.971 | 0.009/0.014 | 0.903/0.907 | +0.4% | NEUTRAL | |tput| < 2.0% or p=0.971 >= 0.01 |
| zunion2* | ZUNION 2 z:__rand_int__ z:__rand_int__ | 10/10 | 3,747 | 3,901 | +4.12% | 0.002 | 0.020/0.003 | 13.767/13.275 | -3.6% | WIN | tput +4.1%, p=0.002 |

VERDICT: WIN (targets: zdiff2, zinter2, zinterstore2, zunion2)

paired.py (`zl.paired.md`):

| workload | rounds | median ratio | cand>base | p (Wilcoxon) | verdict |
|---|---|---|---|---|---|
| smembers | 10 | -0.55% | 2/10 | 0.0840 | NEUTRAL |
| zdiff2 (target) | 10 | +2.31% | 9/10 | 0.0645 | NEUTRAL |
| zinter2 (target) | 10 | -1.01% | 2/10 | 0.0195 | NEUTRAL |
| zinterstore2 (target) | 10 | -1.21% | 3/10 | 0.0488 | NEUTRAL |
| zrange100 | 10 | -0.19% | 5/10 | 0.7695 | NEUTRAL |
| zunion2 (target) | 10 | +4.07% | 9/10 | 0.0039 | WIN |

paired verdict: WIN

## Profiles (`perf/pv-zinap-1210-1201/`, after the A/B, 60 s per workload, perf 30 s from 20 s in)

Main-thread inclusive shares, from the folded stacks:

| frame | zinter2 base | zinter2 cand | zunion2 base | zunion2 cand |
|---|---|---|---|---|
| zuiSdsFromValue | 20.3% | 12.5% | 11.7% | 3.5% |
| sdsnewlen (all callers) | 20.2% | 0.0% | 20.4% | 9.1% (result item) |
| zuiDiscardDirtyValue | 8.1% | 0.0% | | |
| zuiNext | 24.5% | 28.2% | 6.5% | 13.2% |
| zuiNext self | 2.4% | 8.1% | 0.9% | 6.7% |
| hashtableFindBatch / FindPositionForInsert | 42.4% | 44.3% | 31.5% | 32.2% |
| instructions in 5 s (perf stat) | 48.1G | 36.3G | 50.1G | 47.9G |
| cycles in 5 s | 16.5G | 16.6G | 18.4G | 18.9G |

The cand path runs (no `sdsnewlen` under `zuiSdsFromValue`; desktop gdb check before the A/B hit
`sdswrite` <- `zuiSdsFromValue` <- `zuiFindBatch`). zinter2 lost 25% of its instructions at the
same cycles: it is bound by the probe and source-item misses (`hashtableIncrementalFindStep` 25.6%
self, `fbtreePrefetchAhead` 12.9% self), so the removed malloc/free was overlapped work. zuiNext
self grew 2.4% to 8.1% (zinter2) and 0.9% to 6.7% (zunion2). Inferred, not measured: the
per-`zuiNext` memset of the 32 B larger `zsetopval`, or stall time moving there; this is the
candidate for zinter2's -0.9%.

## Correctness

- `make`: no warnings. clang-format 18.1.8 (`~/.local/bin`): no changes.
- `./runtest --clients 4 --baseport 23000 --single unit/type/zset`: 389 ok, 0 err.
- Same with `--valgrind` (`make valgrind`): 389 ok, 0 err, no valgrind reports.
- `diff_noalloc.py` (#284's), base vs cand, seeds 1-3: 3 x 20,000 commands, 0 mismatches.
- `diff_zinter.py` (`results/perf-zinter-batched-find/`), seeds 1-3: 3 x 20,000, 0 mismatches.
- `diffcheck.py` (`results/perf-zset-bulk-load/`): 300 rounds, 1200 comparisons, identical.
- `make -C src test-unit` not run: no data-structure file touched (t_zset.c only).

## Spend

pv-zinap-1210-1201: worst case $6.48, up 12:02 to 13:51 UTC (~$3.9 inferred at $2.16/h).
