# zset-bulk-load-other-paths (HYPOTHESES.md row 65)

**VERDICT: (pending)**

Branch `perf-zset-bulk-load-other-paths`, stacked on `perf-zset-bulk-load` (#280).
Base `b9ad9bdd230ac971a63341571d069164f7300edb` (#280 head), cand
`a9a7d760d9506846de23389953de49f19eea8ba3` (code and tests; this README is a later commit).

## Path chosen

Desktop quick checks (not decision numbers; base build, 10000 x 600 BTREE zsets from `fill_zr.py`):

- RDB load (`DEBUG RELOAD NOSAVE`, perf -F 999): `fbtreeInsert` 18.9% of samples against 64.1%
  under `rdbLoad`, so ~30% of load time.
- listpack to BTREE conversion (`ZADD cz:__rand_int__ __rand_int__ m:__rand_int__`, -r 20000,
  3M requests, so every key converts once at 129 members; perf over the whole run):
  `zsetConvertAndExpand` 3.3% inclusive, `fbtreeInsert` 6.9% total. Under the brief's 10% gate.

RDB load is the larger path and the only one changed. The EC2 gate below repeats it on base.
Conversion was profiled on the desktop only: even a workload built to convert every key spends
3.3% there, so an EC2 profile could not reach 10%.

## Change

`rdbLoadObject` (`src/rdb.c`), RDB_TYPE_ZSET_2 / RDB_TYPE_ZSET: items are created detached
(`orderedIndexItemCreate`) and stored into an array from the end, then `orderedIndexBulkLoad`
(row 58) builds the index once the last item is read. Valkey saves BTREE zsets from the greatest
item to the smallest (`rdbSaveObject`), so filling from the end gives index order. Each item is
compared with the previous one (`orderedIndexItemCompare`, new, `sdscmp` on packed items, the
index's order); if any pair is out of order the array goes through `orderedIndexSortItems` (row 58)
before the bulk load. Error paths free the items not yet in the index (`rdbFreeZsetItems`).

Fallback decision: sort, not per-item insert. The brief allowed insert; sort is one code path,
is already tested by row 58, and handles any order (older or foreign RDBs, crafted RESTORE).

Behavior change: bulk-loaded leaves are full (row 58), so a loaded zset uses less index memory and
the first insert into each leaf splits it. Workload `zadd` measures that after the reload.

## Measurement (pre-registered before r1)

**Method change from the brief.** vph servers run with DEBUG disabled and refuse
`enable-debug-command` in a spec (`spec.py:29`, "vph owns them"; run `pv-zblop-1210-1013` died at
that check before launching anything). A server restart is not reachable from a vph workload
either. So RDB load is timed through RESTORE, which runs the same `rdbLoadObject` zset branch on
a DUMP payload (plus CRC check and command overhead), and is the path MIGRATE and resharding use.
Desktop check (base, not a decision number): under `restoreCommand`, `fbtreeInsert` is 49.1% of
main-thread samples, `rdbLoadObject` 85.3%.

Run `pv-zblop-1210-1022`, spec `pv-zl.yaml`: pv-zs topology, server config and client shape.
Fill `fill_zr.py` unchanged (10000 BTREE zsets x 600 members of 26 B, 4000 sets x 1000).
Workloads per variant per round, in order:

1. `restore` (target, `restore.py`): DUMP every zset (untimed), then 4 connections send pipelined
   batches of 8 `RESTORE z:<i> 0 <payload> REPLACE` on random keys, 5 s warm-up then 30 s counted.
   ops/s = restores per second. The server main thread is saturated at 4 connections (desktop:
   100% CPU at 4 and 8 connections, same throughput). REPLACE frees the old zset each time, in
   both variants.
2. `zrange100` (check, valkey-benchmark): ZRANGE 0 99 on the restored zsets (cand: bulk-loaded).
3. `zadd` (check): ZADD of a new member into a random restored zset (cand's leaves start full).
4. `smembers` (unrelated control).

10 rounds (brief), alternating order via `ab.sh`, one discarded warm-up round `zl-w` (both
variants) before r1. No extension. `verdict.py --targets restore` and `paired.py --targets restore`
on the 10 round files. zrange100 and zadd are judged as controls: a LOSS there is a LOSS.

Gate (brief): stop NEUTRAL if base's index insert (`fbtreeInsert` under `rdbLoadObject`) is under
10% of the main thread in the EC2 profile `prof-base-restore`.

Gate result (EC2, `perf/pv-zblop-1210-1022/prof-base-restore`, before r1): base main thread
`rdbLoadObject` 89.58%, `fbtreeInsert` 33.46%. Above 10%: A/B goes ahead. Cand profile
(`prof-cand-restore`): `fbtreeInsert` absent, `fbtreeBulkLoad` 2.58%, `orderedIndexSortItems`
absent (valkey's DUMP order takes the no-sort path). The bulk path runs.
