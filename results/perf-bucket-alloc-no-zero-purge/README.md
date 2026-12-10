# bucket-alloc-no-zero-purge (HYPOTHESES.md row 88)

**VERDICT: WIN.** ZUNION 2 +7.9%, ZUNIONSTORE 2 +8.1% (10 rounds, 10/10 each, Mann-Whitney
p<0.001, paired p=0.002). No-harm SUNIONSTORE 2 +14.2%. Controls smembers +0.8%, zrange100 +1.3%
(paired +0.9%, -0.3%): flat. Run `pv-bazp-1210-1614`.

Branch `perf-bucket-alloc-no-zero-purge`, stacked on #282 (`perf-zunion-hash-insert`).
Base `e12e1aff700c1ca7cbff5798f6145af680bc5152` (#282 head), cand
`53ca2dcc0f23a1eaafea9001c9cbca4fa62a0bfa` (code commit; results are later commits).

## Plan (pre-registered in commit a6e0101d, 16:14 UTC, before any bench)

The plan is in that commit's `run.sh` and `pv-zs.yaml` header. The README text meant for the same
commit was lost (a push hook blocked the command that wrote it), so this section is written after
the run and restates only what the commit holds: gate bench first, stop if cand does not halve
zunion2 madvise calls; one discarded warm-up round `zs-w`; **10 rounds** `zs-r1..r10` (brief:
expected +5-8%), no extension. Targets zunion2, zunionstore2. Controls smembers, zrange100. No-harm
sunionstore2. Plain builds.

Why sunionstore2 as the no-harm workload: it builds a new table of another type and size per command
(set union of 2 x 1000 from a 20000 universe, ~1950 members, 512 buckets = 32 KB). It is not a case
where calloc is free: in steady state every extent is reused. Fresh-from-OS extents (where memset is
pure cost) appear only while the heap grows; the fill is that case (4000 sets of 1000, 16 KB tables,
all fresh) and is covered by the `used_memory`/RSS check below.

## Why

`resize()` allocated bucket arrays with `zcalloc` (`src/hashtable.c:799` on the base). ZUNION and
SUNIONSTORE build a per-command result table that lazyfree frees (`t_zset.c:2348`
`freeObjAsync`; SUNIONSTORE's overwritten dst likewise). The free lands in the bio thread's tcache,
so the main thread's next allocation of that size recycles a dirty arena extent. With `zero` set,
jemalloc zeroes it with `MADV_DONTNEED` (`ehooks_default_zero_impl` -> `pages_purge_forced`), and
the inserts fault every page back in (zero page, then `wp_page_copy`), each with a TLB-shootdown IPI.
#282's presize makes the ZUNION table 256 buckets x 64 B = 16 KB from the start.

## Change

Bucket arrays up to `ZERO_BY_MEMSET_MAX` (1 MB) are `zmalloc` + `memset`; larger keep `zcalloc`,
which gets fresh pages zeroed for free. 11 lines in `src/hashtable.c`. Request sizes are unchanged.

Reviewer decision: the 1 MB cap (from the brief, not tuned). Below it memset costs 0.3-0.7% of the
main thread here against 4-12% in faults; other caps not measured.

## Gate (EC2, bench `gate`, before the A/B)

`gatestat.sh`: `perf stat -e syscalls:sys_enter_madvise,page-faults` on valkey-server, 10 s starting
12 s into each 60 s workload (`perf/pv-bazp-1210-1614/gate-*.gstat.txt`). Ops/s are from the
profiled gate bench, context only.

| workload | madvise base | madvise cand | page faults base | page faults cand | gate ops/s base / cand |
|---|---|---|---|---|---|
| zunion2 | 37,970 | 2 | 303,728 | 0 | 3,746 / 4,189 |
| zunionstore2 | 43,363 | 0 | 346,904 | 0 | 4,210 / 4,723 |
| sunionstore2 | 62,149 | 0 | 745,776 | 0 | 3,079 / 3,543 |

About one madvise and eight faults per command on base; none on cand.

## Profiles (same bench, perf record 22 s from 28 s in; main thread, inclusive, overlapping)

`perf/pv-bazp-1210-1614/gate-<variant>-<workload>.{svg,folded.txt.gz,report.txt}`.

| workload | variant | page faults | madvise | shootdown IPI | wp_page_copy | memset | any kernel frame |
|---|---|---|---|---|---|---|---|
| zunion2 | base | 4.09% | 2.53% | 3.79% | 2.68% | 0.33% | 10.26% |
| zunion2 | cand | 0.00% | 0.00% | 0.00% | 0.00% | 0.39% | 3.84% |
| zunionstore2 | base | 5.42% | 2.71% | 5.20% | 3.80% | 0.38% | 9.78% |
| zunionstore2 | cand | 0.00% | 0.00% | 0.00% | 0.00% | 0.38% | 2.14% |
| sunionstore2 | base | 8.47% | 2.67% | 4.09% | 4.90% | 0.30% | 12.51% |
| sunionstore2 | cand | 0.00% | 0.00% | 0.00% | 0.00% | 0.70% | 1.48% |

Remaining zunion2 cand top self: `sdsType` 15.6% (base shows the same first touch of the source BTREE
item as `orderedIndexItemGetElement` 14.7%; row 66), `orderedIndexSortItems` 6.3% (row 63), siphash
5.8%, memmove 5.3%. No new hypothesis.

## A/B

Spec `pv-zs.yaml`: #282's spec minus zinter2 (no result-table expand on that path), plus
sunionstore2. Fill `fill_zr.py` unchanged.

`kit/bin/verdict.py $(ls zs-r*.results.json | sort -V) --targets zunion2,zunionstore2` (`zs.verdict.md`):

| workload | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict |
|---|---|---|---|---|---|---|---|---|---|
| smembers | 10/10 | 22,454 | 22,635 | +0.80% | 0.247 | 0.014/0.012 | 2.943/2.919 | -0.8% | NEUTRAL |
| sunionstore2 | 10/10 | 3,162 | 3,611 | +14.20% | 0.000 | 0.008/0.005 | 16.575/14.567 | -12.1% | WIN |
| zrange100 | 10/10 | 104,874 | 106,194 | +1.26% | 1.000 | 0.014/0.025 | 0.811/0.811 | +0.0% | NEUTRAL |
| zunion2* | 10/10 | 3,930 | 4,242 | +7.94% | 0.000 | 0.010/0.008 | 13.311/12.159 | -8.7% | WIN |
| zunionstore2* | 10/10 | 4,444 | 4,801 | +8.05% | 0.000 | 0.009/0.009 | 11.955/10.935 | -8.5% | WIN |

VERDICT: WIN. drift: none.

`kit/bin/paired.py` (`zs.paired.md`): zunion2 +7.37%, zunionstore2 +7.83% (10/10, p=0.002);
sunionstore2 +14.25% (10/10, p=0.002); smembers +0.88% (8/10, p=0.084), zrange100 -0.33% (4/10).
Controls under half the target delta. Paired verdict WIN. Layout replication not triggered (no LOSS).

## Unstable without #282 (desktop, quick check only)

`desk-unstable/`: e0f56bca vs e0f56bca + this commit, same fill, 10 s perf stat under load. Without
#282 the ZUNION table grows 8 KB -> 16 KB mid-command, so the purge still happens:

| workload | madvise base / cand | page faults base / cand | usec/call base / cand |
|---|---|---|---|
| zunion2 | 22,302 / 0 | 181,174 / 16 | 415 / 412 |
| sunionstore2 | 55,651 / 4 | 667,373 / 0 | 339 / 295 |

On unstable, SUNIONSTORE gains about what it does on the stack (-13% usec/call). ZUNION's desktop
number did not move (inferred: the purge is a smaller share of a slower, rehash-bound command; not
measured on EC2). The same desktop check on the #282 stack (`desk/`) gave zunion2 271 -> 244 and
sunionstore2 332 -> 293 usec/call.

## Correctness

- `make`: no warnings. clang-format 18.1.8 applied.
- `make -C src test-unit` (GTEST_CFLAGS/GTEST_LIBS pointed at /usr/local by hand): 993/993 passed (`test-unit.tail.log`).
- `./runtest --clients 4 --baseport 23610 --single unit/type/set --single unit/type/hash --single unit/type/zset --single unit/keyspace`: 686 ok, 0 err (`runtest.log`).
- `make valgrind` + `./runtest --valgrind --clients 4 --baseport 23700 --single unit/type/zset`: 389 ok, 0 err, no valgrind reports (`valgrind-zset.log`).
- `used_memory` after the fill (desktop, `desk*/*/mem.txt`), base vs cand: 583,856,032 vs 583,647,616 on the stack, 583,714,272 vs 583,764,128 on unstable (within 0.04%, run-to-run noise). RSS 636.8 vs 636.7 MB and 640.3 vs 632.5 MB.

## Spend

pv-bazp-1210-1614: worst case $6.48 (ttl 3 h), actual $3.40 (`vph cost`). Rolling 24h after: $249.22 of $1000.

## Commands

```bash
RUN=pv-bazp-1210-1614
./run.sh $RUN 53ca2dcc0f23a1eaafea9001c9cbca4fa62a0bfa   # up, setup, gate (gatestat + srvperf), zs-w, ab.sh zs 10, collect, down
~/perf-valkey/kit/bin/verdict.py $(ls zs-r*.results.json | sort -V) --targets zunion2,zunionstore2
~/perf-valkey/kit/bin/paired.py  $(ls zs-r*.results.json | sort -V) --targets zunion2,zunionstore2
(cd desk && ./gate.sh); (cd desk-unstable && ./gate.sh)   # desktop madvise/fault counts
```
