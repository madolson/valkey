# zinter-batched-find (HYPOTHESES.md row 59)

**VERDICT: LOSS** (by rule: a control lost). Target zinter2 +4.86% (10/10, p<0.001; paired +4.89%,
p=0.002). Control smembers -2.16% (p<0.001; paired -2.12%, 1/10, p=0.0039), past the -2% / p<0.01
LOSS line. SMEMBERS runs no zset code. zrange100 (zset, untouched path) -0.29%, NEUTRAL.

Branch `perf-zinter-batched-find`, stacked on `perf-zrange-fbtree-prefetch` (#277).
Base `6b4cbd814caf9edc6b5ec5c61160c270412ecda3` (#277 head), cand
`99b7ee750dd1c7bea6ffe0d81b5d274b12e14b23`. Run `pv-zibf-1210-0719`. Plain builds (row 57 NEUTRAL;
aligned builds not adopted).

## Change

`src/t_zset.c`, INTER branch of `zunionInterDiffGenericCommand`: take src[0]'s members 16 at a
time (`ZINTER_FIND_BATCH_SIZE`), then for each other input look up the survivors with
`zuiFindBatch`. For a BTREE zset input that is one `hashtableFindBatch` over the marked lookup sds
(the ZMSCORE pattern, `zmscoreReplyWithHashtable`); other encodings fall back to `zuiFind` per
member. Same-object inputs, NaN weights, AGGREGATE and ZINTERCARD LIMIT keep their semantics
(LIMIT stops mid-batch). Results go into the destination in src[0] order as before.

## Pre-registration and gate

Pre-registered before r1 (2026-12-10 07:20 UTC): 10 rounds (brief; expected win unknown and the
zset profiles' controls drift ~2-4%), one discarded warm-up round `zi-w`, no second A/B. Gate: the
base zinter2 profile must show the lookup into the second zset (`zuiFind`/`hashtableFind` under
the ZINTER loop) at >= ~5% of the main thread, else stop NEUTRAL before the A/B.

Gate (base profile, `perf/pv-zibf-1210-0719/prof-base-zinter2.*`): `zuiFind` 54.4% inclusive of
the main thread, `hashtableFind` under it 37.6% (`findKeyInBucketSSE2` 22.9%, `siphash` 10.2%).
Above 5%: go, 10 rounds (`go` written 07:23 UTC before `zi-w`).

## A/B

Spec `pv-zi.yaml`: `pv-zs.yaml` (row 53) with workloads cut to zinter2 (target), zrange100 and
smembers (controls). Fill `fill_zr.py` unchanged (10000 BTREE zsets x 600 members of 26 B, 4000
hashtable sets x 1000). ZINTER of two random zsets is almost always empty, so it measures the
src[0] walk plus 600 probes into the second zset. Warm-up `zi-w` discarded, then `zi-r1..r10`
alternating. No extension.

`kit/bin/verdict.py $(cat zi.files) --targets zinter2` (`zi.verdict.md`), hosts: one c7i.4xlarge
server, one c7i.8xlarge loadgen, AMI ami-024353d98924e8cab, kernel 6.18.65-133.194, drift: none.

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 22,305 | 21,824 | -2.16% | 0.000 | 0.006/0.011 | 2.983/3.039 | +1.9% | LOSS | tput -2.2%, p=0.000 |
| zinter2* | ZINTER 2 z:__rand_int__ z:__rand_int__ | 10/10 | 15,055 | 15,787 | +4.86% | 0.000 | 0.007/0.007 | 3.699/3.535 | -4.4% | WIN | tput +4.9%, p=0.000 |
| zrange100 | ZRANGE z:__rand_int__ 0 99 | 10/10 | 93,679 | 93,409 | -0.29% | 0.353 | 0.014/0.010 | 0.931/0.935 | +0.4% | NEUTRAL | |tput| < 2.0% or p=0.353 >= 0.01 |

`kit/bin/paired.py $(cat zi.files) --targets zinter2` (`zi.paired.md`):

| workload | rounds | median ratio | cand>base | p (Wilcoxon) | verdict |
|---|---|---|---|---|---|
| smembers | 10 | -2.12% | 1/10 | 0.0039 | LOSS |
| zinter2 (target) | 10 | +4.89% | 10/10 | 0.0020 | WIN |
| zrange100 | 10 | -0.72% | 3/10 | 0.2324 | NEUTRAL |

paired verdict: LOSS

## Control

smembers -2.16% lands just past the -2% line. The padding-only A/A in row 57 (same base SHA,
`results/perf-harness-layout-control/`) put plain smembers at -1.25% (3/10) and the plain floor at
1.92%; real builds have moved smembers -2.6% (pv-zsbp-1210-0229), -3.65% (pv-zrpi-1210-0359) and -4.1% (pv-sundl-1209-1233). Inferred, not measured:
this is the same code-layout offset. The rules make it a LOSS; the zinter2 gain is real
(10/10, both tests) but cannot be shown apart from layout with the current harness.

## Profile (EC2, 60 s bench, perf 30 s from 20 s in)

`perf/pv-zibf-1210-0719/prof-{base,cand}-zinter2.*` (also copied under
`~/perf-valkey/results/perf-zinter-batched-find/perf/`). Main thread is 99.99% of samples.
Inclusive shares of the main thread:

| frame | base | cand |
|---|---|---|
| zuiFind / zuiFindBatch | 54.4% | 53.3% |
| hashtableFind / hashtableFindBatch | 37.6% | 37.6% |
| findKeyInBucketSSE2 (bucket miss, serial find) | 22.9% | 0.1% |
| hashtableIncrementalFindStep | 0.6% | 26.4% |
| siphash | 10.2% | 7.3% |
| zuiSdsFromValue (copy of each probed member into a new sds) | 15.6% | 14.0% |
| zuiNext (src[0] walk) | 36.4% | 37.1% |
| orderedIndexItemGetElement <- zuiNext (src[0] item miss; `sdsType` self in cand) | 23.4% | 21.3% |
| IPC (perf stat) | 1.97 | 2.23 |

Where time moved: the probe's bucket misses now overlap across 16 lookups (IPC +13%); the probe's
share stays ~37% because the state machine adds instructions (33.9G to 38.2G in 30 s). The two
other big costs are untouched: the unprefetched src[0] walk (row 53 fixes it, +21.5%) and a
malloc'd sds per probed member (~14-16%), made only so the lookup key can be marked.

## Correctness

- `make`: no warnings.
- `./runtest --clients 4 --baseport 23600 --single unit/type/zset`: 389 passed, 0 failed.
- Differential `diff_zinter.py` vs the base binary (desktop, ports 23790/23791): 3 seeds x 20,000
  random ZINTER / ZINTER WITHSCORES / ZINTERSTORE (+ ZRANGE of dst) / ZINTERCARD [LIMIT] over
  listpack and BTREE zsets, intset/listpack/hashtable sets and a missing key, sizes 0-600 crossing
  the 16 boundary, WEIGHTS incl. 0/inf, AGGREGATE, repeated keys: 0 mismatches (~43% non-empty).
- `make test-unit` not run: no data-structure code touched (command code only).

## Commands

```bash
RUN=pv-zibf-1210-0719
./run.sh $RUN 99b7ee750dd1c7bea6ffe0d81b5d274b12e14b23   # up, setup, prof base, go (10), zi-w, ab.sh zi 10, prof cand, collect, down
~/perf-valkey/kit/bin/verdict.py $(cat zi.files) --targets zinter2
~/perf-valkey/kit/bin/paired.py  $(cat zi.files) --targets zinter2
python3 diff_zinter.py <base port> <cand port> <seed>
```

Spend: about $2.20 actual (`vph down`), worst case $6.48; rolling 24h worst case after: $261.51 of $1000.
