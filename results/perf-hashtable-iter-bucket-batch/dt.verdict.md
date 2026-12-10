runs: pv-hibb-1210-1614:dt-r1, pv-hibb-1210-1614:dt-r2, pv-hibb-1210-1614:dt-r3, pv-hibb-1210-1614:dt-r4, pv-hibb-1210-1614:dt-r5, pv-hibb-1210-1614:dt-r6, pv-hibb-1210-1614:dt-r7, pv-hibb-1210-1614:dt-r8, pv-hibb-1210-1614:dt-r9, pv-hibb-1210-1614:dt-r10
base base ['e0f56bca209b']  cand cand ['dee25a07993e']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| hgetall | HGETALL h:__rand_int__ | 10/10 | 21,456 | 21,105 | -1.63% | 0.052 | 0.010/0.016 | 2.915/2.947 | +1.1% | NEUTRAL | |tput| < 2.0% or p=0.052 >= 0.01 |
| lrange100 | LRANGE l:__rand_int__ 0 99 | 10/10 | 140,441 | 137,200 | -2.31% | 0.011 | 0.021/0.021 | 0.619/0.643 | +3.9% | NEUTRAL | |tput| < 2.0% or p=0.011 >= 0.01 |
| sinter* | SINTER s:__rand_int__ s:__rand_int__ | 10/10 | 22,107 | 21,493 | -2.78% | 0.000 | 0.008/0.008 | 2.603/2.659 | +2.2% | LOSS | tput -2.8%, p=0.000 |
| smembers* | SMEMBERS s:__rand_int__ | 10/10 | 23,932 | 23,787 | -0.61% | 0.481 | 0.015/0.009 | 2.791/2.807 | +0.6% | NEUTRAL | |tput| < 2.0% or p=0.481 >= 0.01 |
| sunion* | SUNION s:__rand_int__ s:__rand_int__ | 10/10 | 3,206 | 3,227 | +0.63% | 0.000 | 0.005/0.004 | 15.879/15.779 | -0.6% | NEUTRAL | |tput| < 2.0% or p=0.000 >= 0.01 |

VERDICT: LOSS (targets: sinter, smembers, sunion)
