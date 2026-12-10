runs: pv-rsh-1210-1401:tpdt-r1, pv-rsh-1210-1401:tpdt-r2, pv-rsh-1210-1401:tpdt-r3
base base ['e0f56bca209b']  cand cand ['1a9464558a74']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| hgetall | HGETALL h:__rand_int__ | 3/3 | 19,285 | 24,138 | +25.16% | 0.100 | 0.109/0.015 | 3.215/2.607 | -18.9% | INCONCLUSIVE | trials 3/3 < 5 |
| hset | HSET h:__rand_int__ f:__rand_int__ __dat | 3/3 | 171,259 | 187,661 | +9.58% | 0.200 | 0.033/0.032 | 0.575/0.503 | -12.5% | INCONCLUSIVE | trials 3/3 < 5 |
| lpush | LPUSH l:__rand_int__ __data__ | 3/3 | 173,021 | 189,884 | +9.75% | 0.100 | 0.020/0.037 | 0.519/0.455 | -12.3% | INCONCLUSIVE | trials 3/3 < 5 |
| lrange100 | LRANGE l:__rand_int__ 0 99 | 3/3 | 126,784 | 124,664 | -1.67% | 0.700 | 0.008/0.018 | 0.695/0.703 | +1.2% | INCONCLUSIVE | trials 3/3 < 5 |
| sinter | SINTER s:__rand_int__ s:__rand_int__ | 3/3 | 19,465 | 19,444 | -0.11% | 1.000 | 0.010/0.003 | 2.895/2.895 | +0.0% | INCONCLUSIVE | trials 3/3 < 5 |
| smembers | SMEMBERS s:__rand_int__ | 3/3 | 21,142 | 20,873 | -1.28% | 1.000 | 0.010/0.018 | 3.095/3.159 | +2.1% | INCONCLUSIVE | trials 3/3 < 5 |
| sunion | SUNION s:__rand_int__ s:__rand_int__ | 3/3 | 2,797 | 9,281 | +231.75% | 0.100 | 0.006/0.004 | 18.159/5.431 | -70.1% | INCONCLUSIVE | trials 3/3 < 5 |

VERDICT: INCONCLUSIVE
