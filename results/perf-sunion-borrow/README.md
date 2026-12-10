# perf-sunion-borrow

**Verdict: WIN.** SUNION of two 1000-member hashtable sets: +71.8% over base and +44.5% over
`presize` (base + the `src/t_set.c` hunk of valkey-io/valkey#5225). p = 0.008 in both, CoV
0.2-0.4%. Controls sdiff and smembers are NEUTRAL.

- Base: valkey-io/valkey `unstable` `c436cab4af62d73be3b8ff4ddf8e13ca08a65788`.
- cand: `perf-sunion-borrow` `83b4f91764d1fa134a4ec283eb27302b246a13bf`.
- presize: `perf-sunion-borrow-presize` `2267fa7e3fccb80bfcb4d1e8dfdf9fe0a0a4a32b` (#5225 t_set.c hunk only).
- Run: `pv-sunborrow-1209-1011`, one c7i.4xlarge server + c7i.8xlarge loadgen, us-west-2a, cluster
  placement. Tool: valkey-benchmark (pv-dt profile: 4000 sets x 1000 members, 50 conns, 4 threads,
  pipeline 1, io-threads 1, 5 s warmup + 30 s). 5 rounds, the order of all 3 variants rotated per round.
  Server restarts and refills per variant per round.

## Change

`src/t_set.c` `sunionDiffGenericCommand`: when there is no STORE key, op is UNION and every existing
input is hashtable-encoded, dedup the sources' sds pointers in a temporary `sdsReplyHashtableType`
table (no destructor). The table is presized to the largest input, as #5225 does, and the reply is
built from it. Then it is released synchronously. STORE, SDIFF, and intset or listpack inputs are
unchanged. SDIFF algorithm 2 was not covered: the pv-dt sdiff shape (2 equal sets) picks algorithm 1,
so no workload here would measure it.

## A/B (verdict.py, pv-sunborrow-1209-1011 sb-r1..r5)

base vs cand:

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| sdiff | SDIFF s:__rand_int__ s:__rand_int__ | 5/5 | 5,128 | 5,230 | +1.98% | 0.008 | 0.006/0.008 | 10.047/9.807 | -2.4% | NEUTRAL | |tput| < 2.0% or p=0.008 >= 0.01 |
| smembers | SMEMBERS s:__rand_int__ | 5/5 | 21,640 | 22,254 | +2.84% | 0.032 | 0.019/0.010 | 3.055/2.975 | -2.6% | NEUTRAL | |tput| < 2.0% or p=0.032 >= 0.01 |
| sunion* | SUNION s:__rand_int__ s:__rand_int__ | 5/5 | 2,732 | 4,694 | +71.80% | 0.008 | 0.004/0.002 | 18.527/10.671 | -42.4% | WIN | tput +71.8%, p=0.008 |

VERDICT: WIN (targets: sunion)

presize vs cand (the part #5225 does not cover):

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| sdiff | SDIFF s:__rand_int__ s:__rand_int__ | 5/5 | 5,209 | 5,230 | +0.40% | 0.095 | 0.008/0.008 | 9.863/9.807 | -0.6% | NEUTRAL | |tput| < 2.0% or p=0.095 >= 0.01 |
| smembers | SMEMBERS s:__rand_int__ | 5/5 | 21,857 | 22,254 | +1.82% | 0.095 | 0.005/0.010 | 3.007/2.975 | -1.1% | NEUTRAL | |tput| < 2.0% or p=0.095 >= 0.01 |
| sunion* | SUNION s:__rand_int__ s:__rand_int__ | 5/5 | 3,249 | 4,694 | +44.47% | 0.008 | 0.003/0.002 | 15.679/10.671 | -31.9% | WIN | tput +44.5%, p=0.008 |

VERDICT: WIN (targets: sunion)

base vs presize (#5225 alone):

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| sdiff | SDIFF s:__rand_int__ s:__rand_int__ | 5/5 | 5,128 | 5,209 | +1.58% | 0.032 | 0.006/0.008 | 10.047/9.863 | -1.8% | NEUTRAL | |tput| < 2.0% or p=0.032 >= 0.01 |
| smembers | SMEMBERS s:__rand_int__ | 5/5 | 21,640 | 21,857 | +1.00% | 0.222 | 0.019/0.005 | 3.055/3.007 | -1.6% | NEUTRAL | |tput| < 2.0% or p=0.222 >= 0.01 |
| sunion* | SUNION s:__rand_int__ s:__rand_int__ | 5/5 | 2,732 | 3,249 | +18.92% | 0.008 | 0.004/0.003 | 18.527/15.679 | -15.4% | WIN | tput +18.9%, p=0.008 |

VERDICT: WIN (targets: sunion)

## Profile (cand and presize, sunion, 60 s, perf 30 s at +20 s, same run)

`perf/prof-{presize,cand}-sunion.*`. The win is larger than the brief's +10-15% because of three costs:

- Member copies: presize `setTypeAddAux` 68.4% of `sunionDiffGenericCommand`, `zmalloc_usable` 12.2%.
  cand `hashtableAdd` 52.4%, `zmalloc_usable` 0.1%.
- Lazyfree: `lazyfree-lazy-server-del` is `yes` by default, so base and presize hand every
  ~2000-member temp set to `freeObjAsync`. `bio_lazy_free` was 15.6% of presize samples
  (`sdsAllocSize` 11.3%, `hashtableEmpty` 9.8% of that thread) and 0 for cand.
- Cross-thread frees: the temp set's bucket array is a jemalloc large allocation freed on the bio
  thread, so the main thread's next `hashtableExpand` calloc misses its tcache, zeroes a recycled extent
  via `madvise` (`je_pages_purge_forced`), and takes TLB-shootdown IPIs. In presize,
  `smp_call_function_many_cond` was 6.15% self on the main thread and `madvise` 2.4% of the command.
  cand frees on the main thread and shows neither.
- perf stat: presize 2.44 IPC, cand 2.97 IPC.

What is left in cand: `hashtableNext` 27% (iterating 2 sources plus the temp table), `siphash` 15%,
`rehashEntry` 9%. The temp table still grows from the largest input (1000) to the union (~1950).

## Correctness

- `make`: no warnings.
- `./runtest --single unit/type/set --clients 4 --baseport 23400`: 122 passed, 0 failed.

## Commands

```bash
RUN=pv-sunborrow-1209-1011
results/perf-sunion-borrow/run-sb.sh $RUN 5     # up, setup 3 variants, 5 rotated rounds, profile, down
kit/bin/verdict.py results/perf-sunion-borrow/$RUN/sb-r*.results.json --base base --cand cand --targets sunion
kit/bin/verdict.py results/perf-sunion-borrow/$RUN/sb-r*.results.json --base presize --cand cand --targets sunion
kit/bin/prof_summary.py perf/prof-cand-sunion.folded.txt.gz --thread valkey-server --within sunionDiffGenericCommand.constprop.0
```

Spend: run `pv-sunborrow-1209-1011` $1.64 (vph cost), budget worst case $6.48.
