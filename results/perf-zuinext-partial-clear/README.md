# zuinext-partial-clear (HYPOTHESES.md row 81)

**VERDICT: WIN.** ZINTER 2 +11.9% (Mann-Whitney p<0.001; paired +12.09%, 10/10, p=0.002) and
ZINTERSTORE 2 +9.6% (paired +11.42%, 10/10, p=0.002). ZUNION 2 +2.2% (p=0.063) and ZDIFF 2 +3.4%
(p=0.052; paired +1.92%, 9/10, p=0.006) are NEUTRAL by rule. Controls smembers +1.7% / paired
-0.74%, zrange100 -1.3% / paired -0.56%: the paired control rule holds (0.74% < half of 11.42%).
No LOSS, so Layout replication does not apply. Run `pv-zpc-1210-1406`.

Branch `perf-zuinext-partial-clear`, stacked on `perf-zinter-no-alloc-on-prefetch` (#286). Base
`1f19559c9d82724caf98beba7a0a07e5780642cc` (#286 head; code `416e59764`), cand
`c7218cddcbdfdc0f41b098e3a4bcdfb446266635` (code commit).

## Pre-registration (written 2026-12-10 14:07 UTC, before zl-w)

Run `pv-zpc-1210-1406`. Base `1f19559c9d82724caf98beba7a0a07e5780642cc` (#286 head,
`perf-zinter-no-alloc-on-prefetch`), cand `c7218cddcbdfdc0f41b098e3a4bcdfb446266635`. Plain builds.
Spec `pv-zl.yaml` = #286's spec unchanged, fill `fill_zr.py` unchanged. Targets zinter2, zunion2,
zinterstore2, zdiff2; controls smembers, zrange100.

10 rounds (brief: expected +2-4%, under MDE), one discarded warm-up round `zl-w`, no extension, no
second A/B. Decision by verdict.py and paired.py with HARNESS.md "Layout replication". Profiles
(base and cand: zinter2, zunion2, zdiff2) run after the A/B on the same hosts. A layout replication,
if triggered, cannot finish before the 20:40 UTC credential cutoff only if this run ends after
~18:00 UTC; otherwise it runs as a second pre-registered run.

## Gate: where zuiNext's self samples are (before the A/B)

Brief condition: stop NEUTRAL if the memset is not where the samples are. It is.

Source: #286's cand profile, `pv-zinap-1210-1201` `prof-cand-zinter2` and `prof-cand-zunion2`
(`perf script` from `s3://.../runs/pv-zinap-1210-1201/logs/pvperf/`, copies in `annot/`). Leaf
samples whose inline chain contains `zuiNext`, by offset:

| profile | leaf samples in zuiNext | at `zuiNext+0x33` | next offset |
|---|---|---|---|
| cand zinter2 | 1387 of 14986 | 659 (48%) | +0x36: 122 |
| cand zunion2 | 1072 of 27010 | 872 (81%) | +0x0: 29 |

The profiled binary was not kept, so `annot/build/` rebuilds it from the vph source artifact
(`artifacts/src/madolson-valkey-416e5976...tar.gz`) in `amazonlinux:2023` with gcc 11.5.0 and plain
`make`, as vph does. Layout matches the profile (`zuiSdsFromValue+0x75` is the return address of
`call sdswrite`; every offset in the table lands on an instruction boundary). Disassembly
(`annot/zuiNext.base.asm`):

```
  614396:  xor    %eax,%eax
  614398:  mov    $0xe,%ecx          # 14 qwords = 112 B = sizeof(zsetopval)
  61439d:  mov    %r12,%rdi
  6143a0:  rep stos %rax,%es:(%rdi)
  6143a3:  mov    0x8(%rbx),%eax     # zuiNext+0x33: sample skid lands here
```

`zuiNext+0x33` is the instruction after `rep stosq`. Cand (`annot/zuiNext.cand.asm`, same
toolchain): one `pxor` plus five stores (`movl` flags, `movl` elen, `movq` ell, `movq` score,
`movups` ele+estr), no `rep stos`.

## Change

`src/t_zset.c` `zuiNext`: replace `memset(val, 0, sizeof(zsetopval))` with stores to flags, ele,
estr, elen, ell, score. `_buf` is no longer cleared. Its only accesses are `sizeof(val->_buf)` and
the `sdswrite` into it in `zuiSdsFromValue`, which writes the header, bytes and terminator and sets
`ele`; nothing reads `_buf` except through `ele` (`grep -n _buf src/t_zset.c`). The #283 batch
`vals[ZINTER_FIND_BATCH_SIZE]` keeps its once-per-command `memset`; `zuiDiscardDirtyValue` reads
only flags and ele, both still cleared.

## A/B

Spec `pv-zl.yaml` (#286's, unchanged; fill `fill_zr.py`: 10000 BTREE zsets x 600 members of 26 B,
4000 hashtable sets x 1000). Warm-up `zl-w` discarded, rounds `zl-r1..r10`, alternating order.

```
. ~/perf-valkey/kit/env.sh
~/perf-valkey/kit/bin/budget.sh 6.48
./run.sh pv-zpc-1210-1406            # up, setup (base/cand SHAs above), zl-w, ab.sh 10 rounds, profiles, down
~/perf-valkey/kit/bin/verdict.py $(cat zl.files) --targets zinter2,zunion2,zinterstore2,zdiff2
~/perf-valkey/kit/bin/paired.py  $(cat zl.files) --targets zinter2,zunion2,zinterstore2,zdiff2
```

verdict.py (`zl.verdict.md`; hosts c7i.4xlarge server, c7i.8xlarge loadgen, ami-024353d98924e8cab,
kernel 6.18.65-133.194; drift: none):

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 21,650 | 22,014 | +1.68% | 0.739 | 0.037/0.032 | 3.039/2.987 | -1.7% | NEUTRAL | |tput| < 2.0% or p=0.739 >= 0.01 |
| zdiff2* | ZDIFF 2 z:__rand_int__ z:__rand_int__ | 10/10 | 5,717 | 5,912 | +3.41% | 0.052 | 0.026/0.029 | 9.103/8.851 | -2.8% | NEUTRAL | |tput| < 2.0% or p=0.052 >= 0.01 |
| zinter2* | ZINTER 2 z:__rand_int__ z:__rand_int__ | 10/10 | 18,723 | 20,946 | +11.87% | 0.000 | 0.025/0.025 | 2.963/2.679 | -9.6% | WIN | tput +11.9%, p=0.000 |
| zinterstore2* | ZINTERSTORE zdst 2 z:__rand_int__ z:__ra | 10/10 | 19,010 | 20,840 | +9.62% | 0.000 | 0.026/0.027 | 2.927/2.683 | -8.3% | WIN | tput +9.6%, p=0.000 |
| zrange100 | ZRANGE z:__rand_int__ 0 99 | 10/10 | 99,034 | 97,796 | -1.25% | 0.280 | 0.021/0.019 | 0.843/0.851 | +0.9% | NEUTRAL | |tput| < 2.0% or p=0.280 >= 0.01 |
| zunion2* | ZUNION 2 z:__rand_int__ z:__rand_int__ | 10/10 | 4,033 | 4,120 | +2.16% | 0.063 | 0.029/0.025 | 12.843/12.655 | -1.5% | NEUTRAL | |tput| < 2.0% or p=0.063 >= 0.01 |

VERDICT: WIN (targets: zdiff2, zinter2, zinterstore2, zunion2)

paired.py (`zl.paired.md`):

| workload | rounds | median ratio | cand>base | p (Wilcoxon) | verdict |
|---|---|---|---|---|---|
| smembers | 10 | -0.74% | 4/10 | 1.0000 | NEUTRAL |
| zdiff2 (target) | 10 | +1.92% | 9/10 | 0.0059 | NEUTRAL |
| zinter2 (target) | 10 | +12.09% | 10/10 | 0.0020 | WIN |
| zinterstore2 (target) | 10 | +11.42% | 10/10 | 0.0020 | WIN |
| zrange100 | 10 | -0.56% | 3/10 | 0.2754 | NEUTRAL |
| zunion2 (target) | 10 | +1.49% | 9/10 | 0.0645 | NEUTRAL |

paired verdict: WIN

## Profiles (`perf/pv-zpc-1210-1406/`, after the A/B, 60 s per workload, perf 30 s from 20 s in)

| | zinter2 base | zinter2 cand | zunion2 base | zunion2 cand |
|---|---|---|---|---|
| zuiNext self | 7.61% | 3.05% | 2.79% | 1.07% |
| fbtreePrefetchAhead self | 12.57% | 9.55% | 7.87% | 7.88% |
| hashtableIncrementalFindStep self | 25.72% | 29.62% | | |
| instructions in 5 s (perf stat) | 37.9G | 42.4G | 50.6G | 51.7G |
| cycles in 5 s | 17.58G | 17.63G | 19.63G | 19.71G |

zinter2 retires 12% more instructions at the same cycles, which matches its +12% throughput: the
cand executes slightly more instructions per item (six stores where base had four instructions
ending in `rep stosq`), so the gain is cycles, not instructions. zuiNext self
drops 4.6 points and fbtreePrefetchAhead self 3.0 points. Inferred, not measured: the microcoded
`rep stosq` (14 x 8 B per item, 16 items back to back in the #283 batch) costs more than its share
of zuiNext self, and part of it showed as stall in the adjacent fbtreePrefetchAhead loads; removing
it lets the B-tree item misses overlap better. zunion2 and zdiff2 spend far less of their time in
zuiNext (result insert and hashing dominate), so their +1.5 to +3.4% is within reach of the
removed samples and below significance here.

## Correctness

- `make`: no warnings. clang-format (`~/.local/bin/clang-format`): no changes.
- `./runtest --clients 4 --baseport 23000 --single unit/type/zset`: 389 ok, 0 err.
- Same with `--valgrind` (`make valgrind`, separate tree): 389 ok, 0 err, no valgrind reports.
- `results/perf-zinter-no-alloc-on-prefetch/diff_noalloc.py`, base (#286 source) vs cand, seeds 1-3:
  3 x 20,000 commands, 0 mismatches.
- `results/perf-zinter-batched-find/diff_zinter.py`, seeds 1-3: 3 x 20,000, 0 mismatches.
- `make -C src test-unit` not run: no data-structure file touched (t_zset.c only).

## Spend

`pv-zpc-1210-1406`: ttl 3 h, worst case $6.48, actual $3.92 (`vph cost`). budget.sh after teardown:
"own(pv-*) $135.65 + $0 of $400; fleet rolling 24h $254.45 + $0 of $1000".
