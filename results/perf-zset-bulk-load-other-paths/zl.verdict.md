runs: pv-zblop-1210-1022:zl-r1, pv-zblop-1210-1022:zl-r2, pv-zblop-1210-1022:zl-r3, pv-zblop-1210-1022:zl-r4, pv-zblop-1210-1022:zl-r5, pv-zblop-1210-1022:zl-r6, pv-zblop-1210-1022:zl-r7, pv-zblop-1210-1022:zl-r8, pv-zblop-1210-1022:zl-r9, pv-zblop-1210-1022:zl-r10
base base ['b9ad9bdd230a']  cand cand ['a9a7d760d950']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| restore* | RESTORE zset REPLACE | 10/10 | 6,829 | 8,499 | +24.46% | 0.000 | 0.025/0.014 | 0.666/0.560 | -15.9% | WIN | tput +24.5%, p=0.000 |
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 20,813 | 21,041 | +1.10% | 0.075 | 0.014/0.014 | 3.143/3.127 | -0.5% | NEUTRAL | |tput| < 2.0% or p=0.075 >= 0.01 |
| zadd | ZADD z:__rand_int__ __rand_int__ n:__ran | 10/10 | 130,499 | 131,346 | +0.65% | 0.481 | 0.025/0.017 | 0.775/0.759 | -2.1% | NEUTRAL | |tput| < 2.0% or p=0.481 >= 0.01 |
| zrange100 | ZRANGE z:__rand_int__ 0 99 | 10/10 | 102,963 | 101,718 | -1.21% | 0.481 | 0.017/0.016 | 0.871/0.871 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.481 >= 0.01 |

VERDICT: WIN (targets: restore)
