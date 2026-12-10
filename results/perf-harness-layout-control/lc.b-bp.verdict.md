runs: pv-lc-1210-0523:lc-r1, pv-lc-1210-0523:lc-r2, pv-lc-1210-0523:lc-r3, pv-lc-1210-0523:lc-r4, pv-lc-1210-0523:lc-r5, pv-lc-1210-0523:lc-r6, pv-lc-1210-0523:lc-r7, pv-lc-1210-0523:lc-r8, pv-lc-1210-0523:lc-r9, pv-lc-1210-0523:lc-r10
base b ['6b4cbd814caf']  cand bp ['71ba11b32f8d']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| hgetall | HGETALL h:__rand_int__ | 10/10 | 20,655 | 20,659 | +0.02% | 0.631 | 0.024/0.022 | 3.031/3.015 | -0.5% | NEUTRAL | |tput| < 2.0% or p=0.631 >= 0.01 |
| sdiff | SDIFF s:__rand_int__ s:__rand_int__ | 10/10 | 5,611 | 5,593 | -0.31% | 0.631 | 0.021/0.025 | 9.255/9.339 | +0.9% | NEUTRAL | |tput| < 2.0% or p=0.631 >= 0.01 |
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 22,473 | 22,012 | -2.05% | 0.165 | 0.035/0.034 | 2.963/3.007 | +1.5% | NEUTRAL | |tput| < 2.0% or p=0.165 >= 0.01 |
| zunion2 | ZUNION 2 z:__rand_int__ z:__rand_int__ | 10/10 | 2,620 | 2,605 | -0.59% | 0.684 | 0.022/0.018 | 19.671/19.775 | +0.5% | NEUTRAL | |tput| < 2.0% or p=0.684 >= 0.01 |

VERDICT: NEUTRAL
