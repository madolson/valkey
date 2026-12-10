runs: pv-zpp-1210-1049:zpp-r1, pv-zpp-1210-1049:zpp-r2, pv-zpp-1210-1049:zpp-r3, pv-zpp-1210-1049:zpp-r4, pv-zpp-1210-1049:zpp-r5, pv-zpp-1210-1049:zpp-r6, pv-zpp-1210-1049:zpp-r7, pv-zpp-1210-1049:zpp-r8, pv-zpp-1210-1049:zpp-r9, pv-zpp-1210-1049:zpp-r10
base base ['1e1c39446b31']  cand cand ['7c8fcbd49f1e']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 22,476 | 22,579 | +0.46% | 0.912 | 0.032/0.017 | 2.931/2.927 | -0.1% | NEUTRAL | |tput| < 2.0% or p=0.912 >= 0.01 |
| zinter2* | ZINTER 2 z:__rand_int__ z:__rand_int__ | 10/10 | 19,597 | 18,665 | -4.76% | 0.000 | 0.010/0.014 | 2.911/3.043 | +4.5% | LOSS | tput -4.8%, p=0.000 |
| zinter3* | ZINTER 3 z:__rand_int__ z:__rand_int__ z | 10/10 | 19,516 | 18,452 | -5.45% | 0.000 | 0.018/0.015 | 2.919/3.067 | +5.1% | LOSS | tput -5.5% <= -5.0% |
| zintercard2* | ZINTERCARD 2 z:__rand_int__ z:__rand_int | 10/10 | 19,667 | 18,759 | -4.61% | 0.000 | 0.018/0.016 | 2.895/3.023 | +4.4% | LOSS | tput -4.6%, p=0.000 |
| zrange100 | ZRANGE z:__rand_int__ 0 99 | 10/10 | 94,949 | 94,129 | -0.86% | 0.739 | 0.025/0.021 | 0.899/0.923 | +2.7% | NEUTRAL | |tput| < 2.0% or p=0.739 >= 0.01 |

VERDICT: LOSS (targets: zinter2, zinter3, zintercard2)
