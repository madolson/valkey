runs: pv-bazp-1210-1614:zs-r1, pv-bazp-1210-1614:zs-r2, pv-bazp-1210-1614:zs-r3, pv-bazp-1210-1614:zs-r4, pv-bazp-1210-1614:zs-r5, pv-bazp-1210-1614:zs-r6, pv-bazp-1210-1614:zs-r7, pv-bazp-1210-1614:zs-r8, pv-bazp-1210-1614:zs-r9, pv-bazp-1210-1614:zs-r10
base base ['e12e1aff700c']  cand cand ['53ca2dcc0f23']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 22,454 | 22,635 | +0.80% | 0.247 | 0.014/0.012 | 2.943/2.919 | -0.8% | NEUTRAL | |tput| < 2.0% or p=0.247 >= 0.01 |
| sunionstore2 | SUNIONSTORE sdst 2 s:__rand_int__ s:__ra | 10/10 | 3,162 | 3,611 | +14.20% | 0.000 | 0.008/0.005 | 16.575/14.567 | -12.1% | WIN | tput +14.2%, p=0.000 |
| zrange100 | ZRANGE z:__rand_int__ 0 99 | 10/10 | 104,874 | 106,194 | +1.26% | 1.000 | 0.014/0.025 | 0.811/0.811 | +0.0% | NEUTRAL | |tput| < 2.0% or p=1.000 >= 0.01 |
| zunion2* | ZUNION 2 z:__rand_int__ z:__rand_int__ | 10/10 | 3,930 | 4,242 | +7.94% | 0.000 | 0.010/0.008 | 13.311/12.159 | -8.7% | WIN | tput +7.9%, p=0.000 |
| zunionstore2* | ZUNIONSTORE zdst 2 z:__rand_int__ z:__ra | 10/10 | 4,444 | 4,801 | +8.05% | 0.000 | 0.009/0.009 | 11.955/10.935 | -8.5% | WIN | tput +8.1%, p=0.000 |

VERDICT: WIN (targets: zunion2, zunionstore2)
