runs: pv-zsbp-1210-0229:zs-r1, pv-zsbp-1210-0229:zs-r2, pv-zsbp-1210-0229:zs-r3, pv-zsbp-1210-0229:zs-r4, pv-zsbp-1210-0229:zs-r5, pv-zsbp-1210-0229:zs-r6, pv-zsbp-1210-0229:zs-r7, pv-zsbp-1210-0229:zs-r8, pv-zsbp-1210-0229:zs-r9, pv-zsbp-1210-0229:zs-r10
base base ['6b4cbd814caf']  cand cand ['1762699a61d2']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 24,298 | 23,658 | -2.63% | 0.000 | 0.011/0.020 | 2.739/2.823 | +3.1% | LOSS | tput -2.6%, p=0.000 |
| zinter2* | ZINTER 2 z:__rand_int__ z:__rand_int__ | 10/10 | 17,114 | 20,801 | +21.54% | 0.000 | 0.031/0.027 | 3.263/2.731 | -16.3% | WIN | tput +21.5%, p=0.000 |
| zunion2* | ZUNION 2 z:__rand_int__ z:__rand_int__ | 10/10 | 2,707 | 2,955 | +9.14% | 0.000 | 0.021/0.020 | 18.855/17.295 | -8.3% | WIN | tput +9.1%, p=0.000 |
| zunionstore2* | ZUNIONSTORE zdst 2 z:__rand_int__ z:__ra | 10/10 | 2,970 | 3,246 | +9.30% | 0.000 | 0.014/0.016 | 17.439/16.063 | -7.9% | WIN | tput +9.3%, p=0.000 |

VERDICT: LOSS (targets: zinter2, zunion2, zunionstore2)
