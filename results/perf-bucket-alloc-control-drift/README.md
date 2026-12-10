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
