runs: pv-zssr-1210-0807:zs-r1, pv-zssr-1210-0807:zs-r2, pv-zssr-1210-0807:zs-r3, pv-zssr-1210-0807:zs-r4, pv-zssr-1210-0807:zs-r5, pv-zssr-1210-0807:zs-r6, pv-zssr-1210-0807:zs-r7, pv-zssr-1210-0807:zs-r8, pv-zssr-1210-0807:zs-r9, pv-zssr-1210-0807:zs-r10
base base ['85b8e4aac71e']  cand cand ['0ac875349c33']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 21,713 | 20,913 | -3.69% | 0.001 | 0.029/0.016 | 3.039/3.147 | +3.6% | LOSS | tput -3.7%, p=0.001 |
| zrange100 | ZRANGE z:__rand_int__ 0 99 | 10/10 | 103,539 | 101,801 | -1.68% | 0.529 | 0.056/0.051 | 0.855/0.863 | +0.9% | NEUTRAL | |tput| < 2.0% or p=0.529 >= 0.01 |
| zunion2* | ZUNION 2 z:__rand_int__ z:__rand_int__ | 10/10 | 3,583 | 3,658 | +2.09% | 0.023 | 0.031/0.029 | 14.379/14.047 | -2.3% | NEUTRAL | |tput| < 2.0% or p=0.023 >= 0.01 |
| zunion2u* | ZUNION 2 u:__rand_int__ u:__rand_int__ | 10/10 | 3,792 | 3,680 | -2.94% | 0.023 | 0.021/0.016 | 13.579/13.959 | +2.8% | NEUTRAL | |tput| < 2.0% or p=0.023 >= 0.01 |
| zunionstore2* | ZUNIONSTORE zdst 2 z:__rand_int__ z:__ra | 10/10 | 4,058 | 4,154 | +2.37% | 0.015 | 0.021/0.021 | 12.823/12.555 | -2.1% | NEUTRAL | |tput| < 2.0% or p=0.015 >= 0.01 |

VERDICT: LOSS (targets: zunion2, zunion2u, zunionstore2)
