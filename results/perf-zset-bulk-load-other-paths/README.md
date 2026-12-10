# zset-bulk-load-other-paths (HYPOTHESES.md row 65)

**VERDICT: WIN.** RESTORE of 600-member BTREE zsets +24.5% (10 rounds, 10/10, Mann-Whitney
p<0.001; paired +24.7%, p=0.002), p99 -15.9%. Checks on the restored zsets are flat: zrange100
-1.2% (p=0.48), zadd +0.7% (p=0.48); control smembers +1.1% (p=0.075). Every control's paired
|delta| (max 1.13%) is under half the target's. Run `pv-zblop-1210-1022`.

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

## A/B

`kit/bin/verdict.py $(ls zl-r*.results.json | sort -V) --targets restore` (`zl.verdict.md`):

| workload | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict |
|---|---|---|---|---|---|---|---|---|---|
| restore* | 10/10 | 6,829 | 8,499 | +24.46% | 0.000 | 0.025/0.014 | 0.666/0.560 | -15.9% | WIN |
| smembers | 10/10 | 20,813 | 21,041 | +1.10% | 0.075 | 0.014/0.014 | 3.143/3.127 | -0.5% | NEUTRAL |
| zadd | 10/10 | 130,499 | 131,346 | +0.65% | 0.481 | 0.025/0.017 | 0.775/0.759 | -2.1% | NEUTRAL |
| zrange100 | 10/10 | 102,963 | 101,718 | -1.21% | 0.481 | 0.017/0.016 | 0.871/0.871 | +0.0% | NEUTRAL |

VERDICT: WIN. drift: none. Hosts: c7i.4xlarge server, c7i.8xlarge loadgen, Xeon 8488C,
kernel 6.18.65-133.194.amzn2023, ami-024353d98924e8cab.

`kit/bin/paired.py` (`zl.paired.md`): restore +24.73% (10/10, p=0.0020) WIN; smembers +1.13%
(8/10, p=0.037), zadd +0.29%, zrange100 -0.24%. Paired verdict WIN.

Warm-up round `zl-w` (discarded): restore 6,862 / 8,262.

The zadd check covers the full-leaf behavior change: the first insert into each full leaf splits
it, and over 30 s of ZADD that cost does not show (+0.7%, p=0.48).

## Profiles (`perf/pv-zblop-1210-1022/`, 60 s bench, perf 30 s from 25 s in, before the A/B)

Main thread, inclusive:

| frame | base | cand |
|---|---|---|
| rdbLoadObject | 89.58% | 86.81% |
| fbtreeInsert | 33.46% | - |
| fbtreeBulkLoad | - | 2.58% |
| memcmp via sdscmp | 15.85% (in fbtreeInsert) + 3.44% (leaf search) | 15.24% (order check) |
| hashtableAdd | 13.29% | 17.10% |
| rdbGenericLoadStringObject | 12.83% | 14.37% |
| verifyDumpPayload (CRC) | 4.87% | 5.89% |
| IPC, whole process (perf stat) | 2.15 | 1.82 |

The bulk load cuts the index from 33.5% to 2.6%. What remains is per-item work: allocating the
packed item (`orderedIndexItemCreate` 26.4%, mostly jemalloc), the hashtable insert and the order
check. The order check (`orderedIndexItemCompare`, folded with `leafCmpByValue` by LTO) costs
15.2%, as much as base's top-level compare inside `fbtreeInsert`: one `sdscmp` per item over the
34-byte packed item. Comparing the 8-byte score prefix as an integer first would skip the memcmp
whenever scores differ (new hypothesis, not tested here). bio_lazy_free is 21.7% / 25.4% of
process samples, freeing the REPLACEd zsets on another core.

## Commands

```bash
results/perf-zset-bulk-load-other-paths/run.sh pv-zblop-1210-1022 a9a7d760d9506846de23389953de49f19eea8ba3
# after the gate: echo 10 > results/perf-zset-bulk-load-other-paths/go
kit/bin/verdict.py $(ls zl-r*.results.json | sort -V) --targets restore
kit/bin/paired.py $(ls zl-r*.results.json | sort -V) --targets restore
```

`run.sh`: vph up/setup `pv-zl.yaml` (base `b9ad9bdd2`, cand `a9a7d760d`, both from
madolson/valkey), profile benches `prof-base`/`prof-cand` (`pv-zl-prof.yaml`, 60 s, srvperf 30 s
from 25 s), warm-up `zl-w`, `ab.sh ... zl 10`, collect, down. Cost $2.80.

## Correctness

- `make`: no warnings. clang-format 18.1.8 on touched files.
- `make -C src test-unit`: 993/993 passed.
- `./runtest --single unit/type/zset --clients 4 --baseport 23400`: 392 passed, 0 failed, with
  three new tests: DEBUG RELOAD of 1000 members with ties, +/-inf, 0 and -0 (ZRANGE WITHSCORES,
  ZRANK and ZSCORE of every member identical before and after, then inserts, ZREMRANGEBYRANK and
  a second reload); RESTORE of a hand-built ZSET_2 payload in ascending and shuffled order (the
  sort fallback), checked against the same zset built by ZADD, then ZADD/ZREM on it; a listpack
  zset in the RDB converted to BTREE on load.
- The fallback test fails with the sort disabled (`if (0 && !sorted)`): RESTORE of ascending
  input gives a reversed index (ZRANGE starts at `pinf`).
- `./runtest --clients 4 --baseport 23400 --single integration/rdb --single unit/other --single
  unit/dump --single integration/corrupt-dump --single integration/corrupt-dump-fuzzer`: 247
  passed, 0 failed.
- Base vs cand (desktop): 300 random zsets (5 to 5000 members; scores from -inf, +inf, 0, -0,
  1e300, -1e-300, small integers and random floats; integer-like, short and 0-70 byte members),
  saved by base, loaded by base and by cand: every ZRANGE WITHSCORES, ZRANK and ZSCORE identical
  (md5 of the 838,592-line dump matches).
- Error paths (desktop): 80,000 failing RESTOREs (duplicate member, truncated, NaN score, duplicate
  after out-of-order input), each after 100+ items were allocated: `used_memory` unchanged, no
  leak. An ASAN build segfaults at startup on this desktop (exit 139 on `--version`), so no
  sanitizer run.
