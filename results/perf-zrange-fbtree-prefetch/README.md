# zrange-fbtree-prefetch (HYPOTHESES.md row 43)

**VERDICT: WIN.** Prefetching BTREE zset items 16 ahead of the range reply gives ZRANGE 0 99
+35.0%, with WITHSCORES +48.3%, ZRANGEBYSCORE LIMIT 100 +30.8% (5 rounds each, p=0.008,
all 5/5). Control smembers +7.1% (5/5) on code the change does not touch (see "Control").

Branch `perf-zrange-fbtree-prefetch`, cand `3790c1ee93965764eab72a4be777d60935610101`, base
`5e7b7f02de251093321e43179ada9f47f032cdc9` (the iter-03 base; upstream/unstable was 2 commits
ahead, neither touching t_zset.c, fbtree.* or ordered_index.*).

## Change

`fbtreePrefetchAhead(iter, skip, count, reverse)` (`src/fbtree.c`) prefetches `count` items
starting `skip` past the iterator's next item, crossing into neighbor leaves, without moving the
iterator. It loads only item addresses from `leaf->values[]`, never an item length.
`orderedIndexPrefetchAhead` wraps it. The BTREE branches of `genericZrangebyrankCommand`,
`genericZrangebyscoreCommand` and `genericZrangebylexCommand` (`src/t_zset.c`) prefetch the first
`ZSET_RANGE_PREFETCH_DISTANCE` (16) items before the loop, then item i+16 each step, bounded by the
range length or LIMIT.

## Profile (base, EC2, gate)

Run `pv-zrfp-1210-0107` bench `prof-base`, zrange100 60 s, perf 30 s from 20 s in
(`perf/pv-zrfp-1210-0107/prof-base-zrange100.*`). Main thread:

| symbol | base | cand (`prof-cand`) |
|---|---|---|
| sdsType (`sdslen` <- `orderedIndexItemGetElement` <- `genericZrangebyrankCommand`: first touch of the item header) | 39.8% | gone |
| memmove (element copy into the reply) | 9.6% | 23.7% |
| fbtreePrefetchAhead | - | 7.5% |
| genericZrangebyrankCommand self | 2.5% | 7.0% |
| call() inclusive | 69.2% | 57.9% |
| writeToClient inclusive | 16.1% | 21.8% |
| IPC (perf stat, 5 s) | 1.11 | 1.57 |

Item reads were ~49% of the main thread, far over the 5% gate. The desktop quick check
(`results/iter-03/zrange-prof`) put the same miss in memmove (40.6%); on EC2 the first touch lands
in `sdsType` instead (sds header read before the copy).

## A/B

Pre-registered before r1: 5 rounds (profile share > 10%), one discarded warm-up round `zr-w`,
targets zrange100, zrange100ws, zrangebyscore100, control smembers. Spec `pv-zr.yaml` (copy of
pv-dt: c7i.4xlarge server pinned 0-7, io-threads 1, valkey-benchmark 50 conns, 4 threads, P1,
5 s warm-up + 30 s). Fill `fill_zr.py`: 4000 sets x 1000 (as fill_dt.py) and 10000 zsets x 600
members of 26 B, BTREE, filled round-robin 50 members per zset per round in random score order
(557 MB on the desktop). No extension: no HARNESS.md trigger fired.

`kit/bin/verdict.py $(cat zr.files) --targets zrange100,zrange100ws,zrangebyscore100` (`zr.verdict.md`):

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict |
|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 5/5 | 21,711 | 23,261 | +7.14% | 0.008 | 0.015/0.024 | 3.039/2.863 | -5.8% | WIN |
| zrange100* | ZRANGE z:__rand_int__ 0 99 | 5/5 | 78,487 | 105,952 | +34.99% | 0.008 | 0.051/0.036 | 1.007/0.823 | -18.3% | WIN |
| zrange100ws* | ZRANGE z:__rand_int__ 0 99 WITHSCORES | 5/5 | 56,435 | 83,674 | +48.27% | 0.008 | 0.049/0.034 | 1.311/0.967 | -26.2% | WIN |
| zrangebyscore100* | ZRANGEBYSCORE z:__rand_int__ 200 +inf LIMIT 0 100 | 5/5 | 66,775 | 87,356 | +30.82% | 0.008 | 0.023/0.031 | 1.135/0.951 | -16.2% | WIN |

VERDICT: WIN. drift: none.

`kit/bin/paired.py` (`zr.paired.md`, 5 rounds cannot reach p < 0.01, so informational): zrange100
+32.5%, zrange100ws +44.9%, zrangebyscore100 +28.9%, smembers +7.1%, all 5/5, p=0.0625.

## Control

smembers moved +7.1% in 5/5 rounds. SMEMBERS on hashtable sets runs no zset or fbtree code. It
passes the paired control rule (7.1% < half of the smallest target delta, 15.4%). Likely code
layout (inferred, not measured on EC2): in local builds of base and cand, the smembers path shifts by
0x130-0x380 bytes; `hashtableNext` (23.7% of smembers, BASELINE.md)
moves from offset 32 to 16 in its cache line, `_addReplyPayloadToList` from 0 to 48. The target
effect is 4-7x larger than this offset.

## Correctness

- `make`: no warnings.
- `make -C src test-unit` (gtest from /usr/local, `GTEST_CFLAGS=-I/usr/local/include
  GTEST_LIBS="-L/usr/local/lib64 -lgtest -lgmock -lpthread"`): all 991 passed.
- `./runtest --clients 4 --baseport 23200 --single unit/type/zset`: 389 passed, 0 failed.
- No new unit test: the helper only issues prefetches, so it has no observable result to assert.

## Commands

```bash
RUN=pv-zrfp-1210-0107
./run.sh $RUN            # up, setup, prof base, (flag go), zr-w, ab.sh zr 5, prof cand, collect, down
~/perf-valkey/kit/bin/verdict.py $(cat zr.files) --targets zrange100,zrange100ws,zrangebyscore100
~/perf-valkey/kit/bin/paired.py  $(cat zr.files) --targets zrange100,zrange100ws,zrangebyscore100
```

Spend: run cost ~$1.60 (vph down), worst case $6.48; `vph cost` after: rolling 24h worst case
$288.14 of $1000.

## Follow-ups (inferred from the cand profile)

- `fbtreePrefetchAhead` is 7.5% self: an out-of-TU call per item plus, at a leaf boundary, the
  load of the next leaf's `num_items` and `values[]` (a separate 512 B allocation). Prefetching the
  next leaf when the iterator enters a leaf, or inlining the helper, could cut it.
- memmove is now 23.7%. Part is the copy; part may be items still in flight at distance 16 or the
  second line of items that cross a line boundary. Worth a distance sweep (8/16/32).
- Other BTREE item walks may have the same shape (not checked): ZRANGESTORE uses the same loops
  (covered); `zuiNext` (ZUNION/ZINTER over a BTREE source) and ZRANDMEMBER were not looked at.
