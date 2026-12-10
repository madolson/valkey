runs: pv-ibpd-1210-1757:dt-r1, pv-ibpd-1210-1757:dt-r2, pv-ibpd-1210-1757:dt-r3, pv-ibpd-1210-1757:dt-r4, pv-ibpd-1210-1757:dt-r5, pv-ibpd-1210-1757:dt-r6, pv-ibpd-1210-1757:dt-r7, pv-ibpd-1210-1757:dt-r8, pv-ibpd-1210-1757:dt-r9, pv-ibpd-1210-1757:dt-r10
base base ['e0f56bca209b']  cand cand ['4254145ab97d']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| hgetall | HGETALL h:__rand_int__ | 10/10 | 20,619 | 20,252 | -1.78% | 0.089 | 0.039/0.039 | 2.971/3.015 | +1.5% | NEUTRAL | |tput| < 2.0% or p=0.089 >= 0.01 |
| lrange100 | LRANGE l:__rand_int__ 0 99 | 10/10 | 134,709 | 131,886 | -2.10% | 0.123 | 0.036/0.046 | 0.627/0.663 | +5.7% | NEUTRAL | |tput| < 2.0% or p=0.123 >= 0.01 |
| sinter* | SINTER s:__rand_int__ s:__rand_int__ | 10/10 | 21,020 | 20,527 | -2.35% | 0.143 | 0.037/0.034 | 2.647/2.703 | +2.1% | NEUTRAL | |tput| < 2.0% or p=0.143 >= 0.01 |
| smembers* | SMEMBERS s:__rand_int__ | 10/10 | 22,028 | 22,164 | +0.62% | 0.796 | 0.026/0.031 | 2.867/2.899 | +1.1% | NEUTRAL | |tput| < 2.0% or p=0.796 >= 0.01 |
| sunion* | SUNION s:__rand_int__ s:__rand_int__ | 10/10 | 3,051 | 3,056 | +0.16% | 0.579 | 0.015/0.012 | 16.775/16.719 | -0.3% | NEUTRAL | |tput| < 2.0% or p=0.579 >= 0.01 |

VERDICT: NEUTRAL (targets: sinter, smembers, sunion)
