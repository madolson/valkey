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
