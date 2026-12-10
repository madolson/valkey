# perf-bucket-alloc-unstable (HYPOTHESES.md row 89)

**Verdict: WIN** (verdict.py and paired.py, 10 rounds, run pv-baun-1210-1755). sunionstore2 +11.5%,
zunionstore2 +3.6%, zunion2 +3.1%, all 10/10 rounds. **Caveat:** the controls moved too (zrange100
+6.4% 10/10, smembers +2.4% verdict.py / +1.4% paired), unexplained. Only sunionstore2 clears the
largest control delta; the two ZUNION targets do not.

## Pre-registration (written before the first round, commit e4c3bd30c)

- Base: upstream/unstable e0f56bca209b86899bb434ba7bdc18821fd050eb.
- Cand: base + 53ca2dcc0 cherry-picked (8165e4a084ab57bf9b11fc983fd7bb02c26bbd3a): hashtable bucket
  arrays up to 1 MB zeroed with memset instead of calloc. No conflicts.
- Spec: pv-zs.yaml (copy of results/perf-bucket-alloc-no-zero-purge/pv-zs.yaml, ttl 2.5 h). Driver
  run.sh: gate bench (perf stat madvise/page faults per variant; cand and base profiled), discarded
  warm-up round zs-w, then **10 rounds**, decided up front (expected ZUNION gain small; hard stop
  20:40 UTC leaves no room for an extension).
- Targets: sunionstore2, zunionstore2, zunion2. Controls: smembers, zrange100.

## A/B (pv-baun-1210-1755, zs-r1..r10, `zs.verdict.md`, `zs.paired.md`)

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 22,219 | 22,746 | +2.37% | 0.003 | 0.011/0.012 | 2.971/2.911 | -2.0% | WIN | tput +2.4%, p=0.003 |
| sunionstore2* | SUNIONSTORE sdst 2 s:__rand_int__ s:__ra | 10/10 | 3,273 | 3,649 | +11.48% | 0.000 | 0.004/0.004 | 15.935/14.443 | -9.4% | WIN | tput +11.5%, p=0.000 |
| zrange100 | ZRANGE z:__rand_int__ 0 99 | 10/10 | 75,836 | 80,670 | +6.37% | 0.000 | 0.017/0.007 | 1.055/1.007 | -4.5% | WIN | tput +6.4%, p=0.000 |
| zunion2* | ZUNION 2 z:__rand_int__ z:__rand_int__ | 10/10 | 2,615 | 2,695 | +3.08% | 0.000 | 0.004/0.005 | 19.583/19.095 | -2.5% | WIN | tput +3.1%, p=0.000 |
| zunionstore2* | ZUNIONSTORE zdst 2 z:__rand_int__ z:__ra | 10/10 | 2,841 | 2,944 | +3.62% | 0.000 | 0.004/0.004 | 18.287/17.719 | -3.1% | WIN | tput +3.6%, p=0.000 |

VERDICT: WIN (targets: sunionstore2, zunion2, zunionstore2)

| workload | rounds | median ratio | cand>base | p (Wilcoxon) | verdict |
|---|---|---|---|---|---|
| smembers | 10 | +1.44% | 10/10 | 0.0020 | NEUTRAL |
| sunionstore2 (target) | 10 | +11.54% | 10/10 | 0.0020 | WIN |
| zrange100 | 10 | +6.58% | 10/10 | 0.0020 | WIN |
| zunion2 (target) | 10 | +3.28% | 10/10 | 0.0020 | WIN |
| zunionstore2 (target) | 10 | +3.99% | 10/10 | 0.0020 | WIN |

paired verdict: WIN

Controls by round (`zs-r*.results.json`): zrange100 cand ahead in 10/10 rounds by 3.4% to 9.0%,
both orders. THP is `madvise` on the hosts and `disable-thp yes` on both servers, so huge-page
splitting is ruled out. The controls run on the same server process after the union workloads; a
desktop quick check (`desk/`, one shot each, not a decision) did not show carry-over: cand/base
zrange100 +2.2% before a sunionstore2+zunion2 burst, -2.7% after. Not explained. Layout replication
(HARNESS.md) does not trigger: it is for LOSS through controls.

## Gate (EC2, perf stat 10 s per workload, `perf/pv-baun-1210-1755/gate-*.gstat.txt`)

| workload | madvise base | madvise cand | page faults base | page faults cand | main-thread syscall+fault+IPI base | cand |
|---|---|---|---|---|---|---|
| zunion2 | 25,970 | 0 | 207,744 | 1 | 6.3% | 2.7% |
| zunionstore2 | 28,108 | 1 | 224,880 | 8 | 5.4% | 1.1% |
| sunionstore2 | 64,905 | 2 | 778,816 | 0 | 12.4% | 1.6% |

Share = folded-stack samples of the valkey-server thread containing entry_SYSCALL, asm_exc_page_fault,
smp_call_function or asm_sysvec (`gate-*.folded.txt.gz`). Top of zunion2 cand is unchanged from base:
sdsType/sdslen under orderedIndexItemGetElement ~12.9% (row 66).

## Commands

```
./run.sh pv-baun-1210-1755 8165e4a084ab57bf9b11fc983fd7bb02c26bbd3a > run.log 2>&1
kit/bin/verdict.py $(cat zs.files) --targets sunionstore2,zunionstore2,zunion2
kit/bin/paired.py  $(cat zs.files) --targets sunionstore2,zunionstore2,zunion2
```

## Correctness

- `make`: no warnings.
- `make -C src test-unit` (GTEST_CFLAGS/GTEST_LIBS set for /usr/local): 991/991 passed (`test-unit.log`).
- `./runtest --clients 4 --baseport 23200 --single unit/type/{set,hash,zset} --single unit/keyspace`: 686 ok, 0 err (`runtest.log`).
- `make valgrind` + `./runtest --valgrind --clients 4 --baseport 23300 --single unit/type/zset`: 389 ok, 0 err (`valgrind-zset.log`).
- used_memory after fill, same SHA pair, desktop: 583,714,272 vs 583,764,128 (+0.009%,
  results/perf-bucket-alloc-no-zero-purge/desk-unstable, reused, not rerun); after the desk/ carry
  check 583,952,656 vs 583,896,048.
- Tcl suites ran on the desktop concurrently with the EC2 run (time to the 20:40 hard stop); they
  passed, so nothing was blocked.

## Spend

Worst case $5.40 (2.5 h), actual $3.39.
