# perf-bucket-alloc-control-drift (HYPOTHESES.md row 92)

Explanation row, no new code. Why did row 89's zrange100 control rise +6.4% (10/10, pv-baun-1210-1755)
when the change touches only hashtable.c bucket allocation?

- **H-carry:** base's MADV_DONTNEED churn in the union workloads (26k-65k madvise, 200k-780k page faults
  per 10 s, `results/perf-bucket-alloc-unstable/README.md` gate) penalizes later commands on the same
  server lifetime, base only.
- **H-layout:** code/data layout; appears regardless of order.

## Pre-registration (committed before r1)

- Base: upstream/unstable e0f56bca209b86899bb434ba7bdc18821fd050eb. Cand: 8165e4a084ab57bf9b11fc983fd7bb02c26bbd3a
  (row 89's measured pair, both fetched from madolson/valkey).
- Spec `pv-zsord.yaml`: row 89's pv-zs.yaml (same topology, config, durations, client shape, fill_zr.py),
  ttl 3 h, workloads per server lifetime in this order: zrange100, smembers, zunion2, zunionstore2,
  sunionstore2, zrange100-post, smembers-post (post = identical args). Every round restarts and refills
  per variant.
- Driver `run.sh`: one discarded warm-up round `zsord-w`, then **10 rounds** `zsord-r1..r10`
  (ab.sh, alternating order), then a profile bench `prof` (base and cand, 60 s per workload):
  `gatestat.sh` (perf stat page-faults, madvise, 10 s at 12-22 s) on zrange100, smembers,
  zrange100-post, smembers-post; `srvperf.sh` (22 s at 28-50 s) on zrange100 and zrange100-post.
  Page faults/op = faults in 10 s / (profile-bench ops/s x 10).
- Decided with verdict.py and paired.py, zrange100 and zrange100-post judged separately. Control:
  smembers / smembers-post. No extension planned; at most one by the HARNESS triggers.

### Outcome rules

"~0" means paired |median delta| < 2% (the layout floor, row 57: 1.25-1.92%, pv-lc-1210-0523).
"WIN" means paired WIN as defined in HARNESS.md for one workload (>= +2%, p < 0.01).

| zrange100 (pre) | zrange100-post | base faults/op post vs pre | conclusion |
|---|---|---|---|
| ~0 | >= +3%, paired WIN | post > pre | **H-carry** |
| >= +3%, paired WIN | >= +3%, paired WIN, within 2 points of pre | any | **H-layout** |
| anything else | | | reported as measured; INCONCLUSIVE if verdict.py noise rules hit |

Verdict: RESULT: NEUTRAL if either explanation holds (explanation on line 2); INCONCLUSIVE otherwise.
Never WIN: no new code.

## Outcome: BLOCKED (desktop disk full, Midway credentials lost). No rounds ran.

- `pv-bacd-1210-2100` launched 21:00 UTC (budget.sh: "OK: own(pv-*) $115.13 + $6.48 of $400; fleet
  rolling 24h $221.11 + $6.48 of $1000"). `vph setup` died at 21:02 writing `~/.vph/runs/<run>/state.json`:
  `OSError: [Errno 28] No space left on device` (`run.log`). The EXIT trap took it down: "run
  pv-bacd-1210-2100 is down; it cost about $0.09", both instances terminated.
- The desktop root filesystem (1.3 TB, shared) was at 100%, 2.9 GB free and falling (889 MB at 21:20)
  from writers outside perf-valkey (perf-valkey uses 20 GB, `~/.vph` 0.9 GB).
- The same minute, `~/.midway/cookie` was rewritten to 0 bytes (mtime 21:02). Every AWS call since
  then fails: "Request to IDP URL https://midway-auth.amazon.com/SSO/redirect... did not redirect.
  Status code: 401. You may need to authenticate by running mwinit." Restoring it needs
  `mwinit --fido2` by a human. Polled for a restored cookie until the launch deadline (below).
- Hypotheses are untested. To rerun: free desktop disk, `mwinit`, then
  `run.sh pv-bacd-$(date +%m%d-%H%M)` unchanged (pre-registration above stands; new run id).

## Outcome (rerun, pv-bacd-1211-1940): H-carry refuted. The drift is order-independent.

RESULT: NEUTRAL. zrange100 is +6.3% in cand when it runs first on a fresh, filled server (no union workload
before it), and +4.9% after the unions. Base page faults are 0 per op both before and after the unions.
H-carry predicted ~0 before and a larger gain after; the data shows the reverse on both counts.

Run `pv-bacd-1211-1940` (agent bacd-rerun, iter-07): up 19:40 UTC, warm-up `zsord-w` (discarded), `zsord-r1..r10`,
profile bench `prof`, down 21:51 UTC. Same pre-registration (8566d88d4), same SHAs, same run.sh. Hosts: server
i-0744629809b0bf309 c7i.4xlarge, loadgen i-00c996ddd6a8809b9 c7i.8xlarge, AMI ami-0a2eca9ccbfc264a8, kernel
6.18.65-133.195.amzn2023, drift none.

### verdict.py (`zsord.verdict.md`)

| workload | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 delta | verdict |
|---|---|---|---|---|---|---|---|---|
| zrange100 (pre) | 10/10 | 80,167 | 85,179 | +6.25% | 0.000 | 0.030/0.020 | -3.7% | WIN |
| zrange100-post | 10/10 | 80,038 | 83,933 | +4.87% | 0.000 | 0.031/0.013 | -4.8% | WIN |
| smembers (pre) | 10/10 | 23,642 | 24,131 | +2.07% | 0.000 | 0.014/0.006 | -1.4% | WIN |
| smembers-post | 10/10 | 23,680 | 23,964 | +1.20% | 0.015 | 0.009/0.010 | -0.7% | NEUTRAL |
| zunion2 | 10/10 | 2,725 | 2,798 | +2.66% | 0.000 | 0.005/0.003 | -2.7% | WIN |
| zunionstore2 | 10/10 | 2,959 | 3,043 | +2.84% | 0.000 | 0.003/0.002 | -2.6% | WIN |
| sunionstore2 | 10/10 | 3,473 | 3,769 | +8.54% | 0.000 | 0.003/0.006 | -6.9% | WIN |

### paired.py (`zsord.paired.md`)

| workload | median ratio | cand>base | p |
|---|---|---|---|
| zrange100 (pre) | +8.28% | 10/10 | 0.0020 |
| zrange100-post | +5.29% | 9/10 | 0.0039 |
| smembers (pre) | +2.15% | 10/10 | 0.0020 |
| smembers-post | +0.85% | 9/10 | 0.0039 |
| zunion2 | +2.78% | 10/10 | 0.0020 |
| zunionstore2 | +2.92% | 10/10 | 0.0020 |
| sunionstore2 | +8.52% | 10/10 | 0.0020 |

### Against the outcome rules

- H-carry row: fails. Pre is not ~0 (paired +8.28%, 10/10).
- H-layout row: pre and post are both paired WINs >= +3%. "Within 2 points": 1.38 points on verdict.py medians,
  2.99 on paired medians. The rule did not say which; read strictly by paired, this lands in "anything else,
  reported as measured". Noise rules did not hit (CoV <= 3.1%). Either way the question the row asked is
  answered: the gain does not come from the union workloads. If anything the post gain is smaller, for both
  zrange100 and smembers.

### Profile bench (`prof`, 60 s per workload, one capture each; `perf/pv-bacd-1211-1940/`)

| capture | ops/s | page faults (10 s) | madvise (10 s) | cycles/op | instr/op | element-load hotspot |
|---|---|---|---|---|---|---|
| base zrange100 | 81,057 | 0 | 0 | 45,698 | 48,084 | 44.0% |
| cand zrange100 | 89,718 | 0 | 0 | 40,263 | 47,685 | 37.3% |
| base zrange100-post | 81,804 | 0 | 9 | 44,075 | 49,817 | 42.9% |
| cand zrange100-post | 91,173 | 0 | 7 | 40,557 | 48,163 | 38.2% |

smembers / smembers-post: 0-12 page faults and 0-2 madvise per 10 s, both variants (`*.gstat.txt`). cycles/op and
instr/op are per op over `perf stat`'s 5 s window (`*.stat.txt`; the ops/s come from the profile bench).
"Element-load hotspot" is self samples of `sdsType` plus `genericZrangebyrankCommand`. perf attributes the same
stall to one or the other in different captures of the same binary (base pre: sdsType 41.6%; base post:
genericZrangebyrankCommand 42.8%), so the two are summed. It is the first touch of each element's sds header during
the rank walk.

What the profile shows: cand runs the same instructions per op (-0.8% pre, -3.3% post) in 8-12% fewer cycles, and
the saving sits in that one data-load stall (-6.7 and -4.7 points). Branch misses per op swap between variants
across captures (9.3 vs 18.5 pre, 20.7 vs 9.3 post) and do not track throughput. Inferred, not measured: this looks
like data placement rather than code layout. A code-layout offset usually shows as front-end or branch changes
spread across functions, not as one memory-load hotspot shrinking. The fill is the only phase both variants share
before zrange100 (pre) that runs the changed code: each 1000-member zset grows its hashtable through calloc (base)
or malloc+memset (cand) bucket arrays while its skiplist nodes and sds elements are allocated. How jemalloc lays
those out could differ.

### Consequence for #290

H-layout branch of the brief: #290's ZUNION claim stays out, as now. #290 is not edited (the brief asks for an
edit only under H-carry). Only sunionstore2 (+8.5% here, +11.5% in pv-baun-1210-1755) clearly exceeds the control
movement.

### Commands

```
budget.sh 6.48   # OK: own(pv-*) $17.73 + $6.48 of $400; fleet rolling 24h $12.18 + $6.48 of $1000
nohup ./run.sh pv-bacd-1211-1940 > run2.log 2>&1 &
kit/bin/verdict.py zsord-r*.results.json --targets zrange100,zrange100-post > zsord.verdict.md
kit/bin/paired.py  zsord-r*.results.json --targets zrange100,zrange100-post > zsord.paired.md
kit/bin/prof_summary.py perf/pv-bacd-1211-1940/prof-<variant>-zrange100[-post].folded.txt.gz
```

Correctness: none (no code change). Spend: worst case $6.48 (3 h), actual $4.74 per `vph cost`.

## Follow-up: bacd-fill (row 93)

Fill placement vs layout, `fill/README.md` (pre-registration, outcome).
