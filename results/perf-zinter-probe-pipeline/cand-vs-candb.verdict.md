runs: pv-zpp-1210-1049:zpp-r1, pv-zpp-1210-1049:zpp-r2, pv-zpp-1210-1049:zpp-r3, pv-zpp-1210-1049:zpp-r4, pv-zpp-1210-1049:zpp-r5, pv-zpp-1210-1049:zpp-r6, pv-zpp-1210-1049:zpp-r7, pv-zpp-1210-1049:zpp-r8, pv-zpp-1210-1049:zpp-r9, pv-zpp-1210-1049:zpp-r10
base candb ['2705daf37691']  cand cand ['7c8fcbd49f1e']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 23,365 | 22,579 | -3.37% | 0.052 | 0.031/0.017 | 2.839/2.927 | +3.1% | NEUTRAL | |tput| < 2.0% or p=0.052 >= 0.01 |
| zinter2* | ZINTER 2 z:__rand_int__ z:__rand_int__ | 10/10 | 20,045 | 18,665 | -6.89% | 0.001 | 0.035/0.014 | 2.843/3.043 | +7.0% | LOSS | tput -6.9% <= -5.0% |
| zinter3* | ZINTER 3 z:__rand_int__ z:__rand_int__ z | 10/10 | 19,908 | 18,452 | -7.31% | 0.000 | 0.024/0.015 | 2.871/3.067 | +6.8% | LOSS | tput -7.3% <= -5.0% |
| zintercard2* | ZINTERCARD 2 z:__rand_int__ z:__rand_int | 10/10 | 20,107 | 18,759 | -6.70% | 0.000 | 0.027/0.016 | 2.847/3.023 | +6.2% | LOSS | tput -6.7% <= -5.0% |
| zrange100 | ZRANGE z:__rand_int__ 0 99 | 10/10 | 94,614 | 94,129 | -0.51% | 0.912 | 0.025/0.021 | 0.911/0.923 | +1.3% | NEUTRAL | |tput| < 2.0% or p=0.912 >= 0.01 |

VERDICT: LOSS (targets: zinter2, zinter3, zintercard2)
