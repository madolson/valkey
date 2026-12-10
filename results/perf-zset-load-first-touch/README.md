# zset-load-first-touch (HYPOTHESES.md row 80)

**VERDICT: NEUTRAL (gate failed, no code).** On a startup RDB load of #285 (base
`c1c70c939d2eea9b99aa6416cacf3813bc3839f7`), the frames that are the first read of each just-packed
zset item are **5.42%** of the loading thread, under the brief's 8% gate. Under RESTORE (row 76,
pv-zlocs-1210-1159) the same frames were ~17%. RESTORE overstated the effect, as the brief suspected.

## Gate method

Run `pv-zlft-gate-1210-1401`: one c7i.4xlarge server host only (no loadgen, no vph benchmark), base
build with perf, AL2023 kernel 6.18.65. `ssmload.sh` sends `gen_z.py` and `hostload.sh` over SSM:

1. Fill a fresh valkey-server (port 7101, `--save ''`) through `valkey-cli --pipe` with the zset
   part of row 76's fill_zr.py: 10000 BTREE zsets x 600 members (score permutation, round-robin
   fill) and 5000 x 600 all-ties zsets. Sets dropped: they would dilute the zset-load profile.
   15000 keys, used_memory 634 MB, dump.rdb 315 MB. `SAVE`, shut down.
2. Start a second valkey-server on that dir (port 7102, `--save ''`, same build, `taskset -c 0-7`,
   no vph server running) under `perf record -F 999 --call-graph dwarf` until `INFO persistence`
   reports `loading:0`. Then one load under `perf stat`, then 3 plain timed loads.

dump.rdb was in page cache (just written): this measures CPU, not disk.

Command: `results/perf-zset-load-first-touch/gate.sh` (`PROFILE=1 ssmload.sh RUN gate fill base 3 base`).

## Gate numbers (gate/out/, 1670 samples)

| frame (inclusive, % of loading thread) | share |
|---|---|
| order check `sdscmp` (leafCmpByValue <- rdbLoadObject), the first read of the new item in base | 3.31% |
| `siphash` under `hashtableAdd` (second read) | 2.11% |
| **first-touch total (generous: both)** | **5.42%** |
| `packScoreElement` (writes the item) | 14.30% |
| of which page faults (`asm_exc_page_fault`) | 40.8% of it, ~5.8% of thread |
| `_IO_fread` via `rioFileRead` (3 freads per member: len, string, double) | ~33% inclusive, 23.4% self |
| `crcspeed64little` (`rioGenericUpdateChecksum`) | 10.96% |
| `hashtableAdd` | 13.63% |
| `orderedIndexBulkLoad` | 2.77% |

perf stat (load-stat-base): 5.90e9 cycles, 1.98e10 instructions, **IPC 3.35** (RESTORE profile in
row 76: 1.86 base), 152,853 page faults. Load times (`DB loaded from disk`): 1.566, 1.561, 1.573 s
(plain), 1.583 (perf stat), 1.664 (perf record).

At 1670 samples, 5.42% is ~90 samples; the binomial 95% interval is about 4.3-6.5%, below 8%.

Why it differs from RESTORE (inferred, not measured): at startup jemalloc hands out never-touched
pages, so the cost of a fresh line is paid as a page fault on the write (`packScoreElement`
-> `sdswrite` memset), and the kernel leaves the zeroed line in cache for the following reads. Under
RESTORE REPLACE, freed memory was last touched by the bio thread on another core.

## Correctness

No code change, so none run. Local base build (`make -j8`): no warnings.

## New hypotheses (not filed as code here)

- rio file read path: `_IO_fread` is ~33% of the startup load, three stdio calls per zset member.
  In flight upstream: valkey-io/valkey#5700 ("Buffer RDB and AOF file I/O in rio instead of calling
  stdio per item", open). Duplicate; do not start.
- CRC64 on load: `crcspeed64little` 10.96%, the portable table path. valkey-io/valkey#5625 ("Fix
  CRC64 x86_64 guard typo so the x86 fast paths compile", open) says the x86 fast path does not
  compile today. Duplicate; worth re-profiling after it merges.

## Spend

pv-zlft-gate-1210-1401: worst case $1.60 (budget.sh OK), cost about $0.03 (vph down).
