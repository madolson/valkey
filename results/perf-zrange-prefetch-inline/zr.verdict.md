runs: pv-zrpi-1210-0359:zr-r1, pv-zrpi-1210-0359:zr-r2, pv-zrpi-1210-0359:zr-r3, pv-zrpi-1210-0359:zr-r4, pv-zrpi-1210-0359:zr-r5, pv-zrpi-1210-0359:zr-r6, pv-zrpi-1210-0359:zr-r7, pv-zrpi-1210-0359:zr-r8, pv-zrpi-1210-0359:zr-r9, pv-zrpi-1210-0359:zr-r10
base base ['6b4cbd814caf']  cand cand ['003510bc337b']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 24,566 | 23,670 | -3.65% | 0.000 | 0.010/0.009 | 2.703/2.795 | +3.4% | LOSS | tput -3.6%, p=0.000 |
| zrange100* | ZRANGE z:__rand_int__ 0 99 | 10/10 | 117,006 | 118,016 | +0.86% | 0.529 | 0.021/0.036 | 0.747/0.747 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.529 >= 0.01 |
| zrange100ws* | ZRANGE z:__rand_int__ 0 99 WITHSCORES | 10/10 | 94,656 | 94,153 | -0.53% | 0.853 | 0.036/0.033 | 0.883/0.887 | +0.5% | NEUTRAL | |tput| < 2.0% or p=0.853 >= 0.01 |
| zrangebyscore100* | ZRANGEBYSCORE z:__rand_int__ 200 +inf LI | 10/10 | 96,596 | 97,425 | +0.86% | 0.315 | 0.026/0.030 | 0.899/0.887 | -1.3% | NEUTRAL | |tput| < 2.0% or p=0.315 >= 0.01 |

VERDICT: LOSS (targets: zrange100, zrange100ws, zrangebyscore100)
