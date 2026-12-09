runs: pv-hpb-1209-1432:hpb-r1, pv-hpb-1209-1432:hpb-r2, pv-hpb-1209-1432:hpb-r3, pv-hpb-1209-1432:hpb-r4, pv-hpb-1209-1432:hpb-r5, pv-hpb-1209-1432:hpb-r6, pv-hpb-1209-1432:hpb-r7, pv-hpb-1209-1432:hpb-r8, pv-hpb-1209-1432:hpb-r9, pv-hpb-1209-1432:hpb-r10
base base ['ef4d2d9224fd']  cand cand ['80fb82773115']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| hgetall* | HGETALL h:__rand_int__ | 10/10 | 23,021 | 22,667 | -1.54% | 0.000 | 0.008/0.007 | 2.739/2.799 | +2.2% | NEUTRAL | |tput| < 2.0% or p=0.000 >= 0.01 |
| hkeys | HKEYS h:__rand_int__ | 10/10 | 44,714 | 43,358 | -3.03% | 0.001 | 0.021/0.013 | 1.555/1.607 | +3.3% | LOSS | tput -3.0%, p=0.001 |
| hvals* | HVALS h:__rand_int__ | 10/10 | 31,709 | 32,874 | +3.67% | 0.000 | 0.016/0.014 | 2.063/2.011 | -2.5% | WIN | tput +3.7%, p=0.000 |
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 21,599 | 21,875 | +1.28% | 0.002 | 0.009/0.007 | 3.071/3.031 | -1.3% | NEUTRAL | |tput| < 2.0% or p=0.002 >= 0.01 |

VERDICT: LOSS (targets: hgetall, hvals)
