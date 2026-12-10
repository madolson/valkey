runs: pv-lc-1210-0523:lc-r1, pv-lc-1210-0523:lc-r2, pv-lc-1210-0523:lc-r3, pv-lc-1210-0523:lc-r4, pv-lc-1210-0523:lc-r5, pv-lc-1210-0523:lc-r6, pv-lc-1210-0523:lc-r7, pv-lc-1210-0523:lc-r8, pv-lc-1210-0523:lc-r9, pv-lc-1210-0523:lc-r10
base a ['6b4cbd814caf']  cand ap ['71ba11b32f8d']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| hgetall | HGETALL h:__rand_int__ | 10/10 | 21,110 | 21,108 | -0.01% | 0.796 | 0.014/0.073 | 2.975/2.955 | -0.7% | NEUTRAL | |tput| < 2.0% or p=0.796 >= 0.01 |
| sdiff | SDIFF s:__rand_int__ s:__rand_int__ | 10/10 | 5,678 | 5,648 | -0.53% | 0.280 | 0.013/0.022 | 9.115/9.183 | +0.7% | NEUTRAL | |tput| < 2.0% or p=0.280 >= 0.01 |
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 23,971 | 23,645 | -1.36% | 0.247 | 0.023/0.028 | 2.795/2.827 | +1.1% | NEUTRAL | |tput| < 2.0% or p=0.247 >= 0.01 |
| zunion2 | ZUNION 2 z:__rand_int__ z:__rand_int__ | 10/10 | 2,651 | 2,687 | +1.37% | 0.315 | 0.012/0.020 | 19.295/19.127 | -0.9% | NEUTRAL | |tput| < 2.0% or p=0.315 >= 0.01 |

VERDICT: NEUTRAL
