runs: pv-zpp-1210-1049:zpp-r1, pv-zpp-1210-1049:zpp-r2, pv-zpp-1210-1049:zpp-r3, pv-zpp-1210-1049:zpp-r4, pv-zpp-1210-1049:zpp-r5, pv-zpp-1210-1049:zpp-r6, pv-zpp-1210-1049:zpp-r7, pv-zpp-1210-1049:zpp-r8, pv-zpp-1210-1049:zpp-r9, pv-zpp-1210-1049:zpp-r10
base base ['1e1c39446b31']  cand candb ['2705daf37691']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 22,476 | 23,365 | +3.96% | 0.043 | 0.032/0.031 | 2.931/2.839 | -3.1% | NEUTRAL | |tput| < 2.0% or p=0.043 >= 0.01 |
| zinter2* | ZINTER 2 z:__rand_int__ z:__rand_int__ | 10/10 | 19,597 | 20,045 | +2.29% | 0.075 | 0.010/0.035 | 2.911/2.843 | -2.3% | NEUTRAL | |tput| < 2.0% or p=0.075 >= 0.01 |
| zinter3* | ZINTER 3 z:__rand_int__ z:__rand_int__ z | 10/10 | 19,516 | 19,908 | +2.01% | 0.015 | 0.018/0.024 | 2.919/2.871 | -1.6% | NEUTRAL | |tput| < 2.0% or p=0.015 >= 0.01 |
| zintercard2* | ZINTERCARD 2 z:__rand_int__ z:__rand_int | 10/10 | 19,667 | 20,107 | +2.24% | 0.043 | 0.018/0.027 | 2.895/2.847 | -1.7% | NEUTRAL | |tput| < 2.0% or p=0.043 >= 0.01 |
| zrange100 | ZRANGE z:__rand_int__ 0 99 | 10/10 | 94,949 | 94,614 | -0.35% | 0.684 | 0.025/0.025 | 0.899/0.911 | +1.3% | NEUTRAL | |tput| < 2.0% or p=0.684 >= 0.01 |

VERDICT: NEUTRAL (targets: zinter2, zinter3, zintercard2)
