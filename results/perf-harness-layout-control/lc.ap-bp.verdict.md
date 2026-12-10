runs: pv-lc-1210-0523:lc-r1, pv-lc-1210-0523:lc-r2, pv-lc-1210-0523:lc-r3, pv-lc-1210-0523:lc-r4, pv-lc-1210-0523:lc-r5, pv-lc-1210-0523:lc-r6, pv-lc-1210-0523:lc-r7, pv-lc-1210-0523:lc-r8, pv-lc-1210-0523:lc-r9, pv-lc-1210-0523:lc-r10
base ap ['71ba11b32f8d']  cand bp ['71ba11b32f8d']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| hgetall | HGETALL h:__rand_int__ | 10/10 | 21,108 | 20,659 | -2.13% | 0.105 | 0.073/0.022 | 2.955/3.015 | +2.0% | NEUTRAL | |tput| < 2.0% or p=0.105 >= 0.01 |
| sdiff | SDIFF s:__rand_int__ s:__rand_int__ | 10/10 | 5,648 | 5,593 | -0.96% | 0.353 | 0.022/0.025 | 9.183/9.339 | +1.7% | NEUTRAL | |tput| < 2.0% or p=0.353 >= 0.01 |
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 23,645 | 22,012 | -6.91% | 0.002 | 0.028/0.034 | 2.827/3.007 | +6.4% | LOSS | tput -6.9% <= -5.0% |
| zunion2 | ZUNION 2 z:__rand_int__ z:__rand_int__ | 10/10 | 2,687 | 2,605 | -3.06% | 0.019 | 0.020/0.018 | 19.127/19.775 | +3.4% | NEUTRAL | |tput| < 2.0% or p=0.019 >= 0.01 |

VERDICT: LOSS
