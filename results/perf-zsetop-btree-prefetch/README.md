# zsetop-btree-prefetch (HYPOTHESES.md row 53)

**VERDICT: LOSS** (by rule: the control lost). The targets all won: ZINTER 2 +21.5%, ZUNION 2 +9.1%,
ZUNIONSTORE 2 +9.3% (10 rounds, 10/10 each, p<0.001). Control smembers came in at -2.6%, 0/10,
p<0.001. That passes the -2% / p<0.01 LOSS line, and the overall verdict is LOSS whatever the
targets do. SMEMBERS runs no zset code; see "Control".

Branch `perf-zsetop-btree-prefetch`, stacked on `perf-zrange-fbtree-prefetch` (#277).
Base `6b4cbd814caf9edc6b5ec5c61160c270412ecda3` (#277 head), cand
`1762699a61d2b010c777958dde52fb8291d35022`.

## Change

`src/t_zset.c`, BTREE only:
- `zuiNext`: prefetch the first `ZSET_RANGE_PREFETCH_DISTANCE` (16) items on the first step, then
  item i+16 on each step (`orderedIndexPrefetchAhead(..., reverse=true)`, the direction zuiNext walks).
- Non-STORE reply loop of `zunionInterDiffGenericCommand`: same pattern, forward, as a counted loop
  like the range replies.
- `ZSET_RANGE_PREFETCH_DISTANCE` moved above `zuiNext`.

## Profile (base, EC2, gate)

Run `pv-zsbp-1210-0229`, bench `prof-base`, zunion2 60 s, perf 30 s from 20 s in
(`perf/pv-zsbp-1210-0229/prof-base-zunion2.*`; cand: `prof-cand-zunion2.*`). Main thread, which is
91.2% of samples (bio_lazy_free has the rest):

| frame | base | cand |
|---|---|---|
| orderedIndexItemGetElement <- zuiNext (first touch of the source item: sdsType <- sdslen) | 8.46% | 0.28% (sdsType under it) |
| orderedIndexItemGetElement <- reply loop | 1.36% | (in 1.58% total) |
| zuiNext inclusive | 11.72% | 4.00% |
| fbtreePrefetchAhead | - | 2.76% |
| orderedIndexInsertItem inclusive (step 2: index build) | 34.95% | 39.64% |
| hashtableFindPositionForInsert inclusive | 21.41% | 20.74% |
| IPC (perf stat) | 2.28 | 2.57 |

Gate: 9.8% item reads, so above 5%. Below 10%, so 10 rounds as the brief says, decided and written
(`go` = 10) before r1. The BTREE branch of `zuiNext` runs (`orderedIndexPrev` under it).

## A/B

Spec `pv-zs.yaml`: a copy of #277's `pv-zr.yaml` with the same hosts, server config, durations and
client shape. Only the workloads changed. Fill `fill_zr.py` is unchanged (10000 BTREE zsets x 600
members of 26 B, 4000 sets x 1000). Each `__rand_int__` is drawn independently, so every command
reads two random zsets. ZUNIONSTORE writes one fixed dst key `zdst`. ZINTER of two random zsets is
almost always empty (random member suffixes), so it measures the source walk plus the probe into
the second zset. One discarded warm-up round `zs-w`, then 10 alternating rounds `zs-r1..r10`. No
extension.

`kit/bin/verdict.py $(cat zs.files) --targets zunion2,zinter2,zunionstore2` (`zs.verdict.md`):

| workload | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict |
|---|---|---|---|---|---|---|---|---|---|
| smembers | 10/10 | 24,298 | 23,658 | -2.63% | 0.000 | 0.011/0.020 | 2.739/2.823 | +3.1% | LOSS |
| zinter2* | 10/10 | 17,114 | 20,801 | +21.54% | 0.000 | 0.031/0.027 | 3.263/2.731 | -16.3% | WIN |
| zunion2* | 10/10 | 2,707 | 2,955 | +9.14% | 0.000 | 0.021/0.020 | 18.855/17.295 | -8.3% | WIN |
| zunionstore2* | 10/10 | 2,970 | 3,246 | +9.30% | 0.000 | 0.014/0.016 | 17.439/16.063 | -7.9% | WIN |

VERDICT: LOSS. drift: none.

`kit/bin/paired.py` (`zs.paired.md`): zinter2 +19.0%, zunion2 +8.5%, zunionstore2 +8.5% (10/10,
p=0.002); smembers -2.7% (0/10, p=0.002), so paired LOSS too.

## Control

SMEMBERS on hashtable sets does not reach `t_zset.c`. A consistent -2.7% on untouched code is the
code-layout offset HARNESS.md already records (pv-sundl-1209-1233 smembers -3.3%, 0/10). In the
other direction, #277 got smembers +7.1% on its base. Inferred, not measured on the EC2 binaries:
the change shifts every function linked after t_zset.o. In local desktop builds,
`hashtableNext` (23.7% of smembers, BASELINE.md) moves from line offset 16 to 48 between the
#277 build and this one, and `addReplyBulkCBuffer` from 16 to 0. The rules make this a LOSS.
A WIN would need the layout offset separated from the change (see result.md).

## Correctness

- `make`: no warnings.
- `make -C src test-unit` (gtest from /usr/local): 991/991 passed.
- `./runtest --clients 4 --baseport 23200 --single unit/type/zset`: 389 passed, 0 failed.

## Commands

```bash
RUN=pv-zsbp-1210-0229
./run.sh $RUN 1762699a61d2b010c777958dde52fb8291d35022   # up, setup, prof base, go (10), zs-w, ab.sh zs 10, prof cand, collect, down
~/perf-valkey/kit/bin/verdict.py $(cat zs.files) --targets zunion2,zinter2,zunionstore2
~/perf-valkey/kit/bin/paired.py  $(cat zs.files) --targets zunion2,zinter2,zunionstore2
```

Spend: $2.72 actual (`vph cost`), worst case $6.48; rolling 24h worst case after: $281.08 of $1000.
