runs: pv-zibf-1210-0719:zi-r1, pv-zibf-1210-0719:zi-r2, pv-zibf-1210-0719:zi-r3, pv-zibf-1210-0719:zi-r4, pv-zibf-1210-0719:zi-r5, pv-zibf-1210-0719:zi-r6, pv-zibf-1210-0719:zi-r7, pv-zibf-1210-0719:zi-r8, pv-zibf-1210-0719:zi-r9, pv-zibf-1210-0719:zi-r10
base base ['6b4cbd814caf']  cand cand ['99b7ee750dd1']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 22,305 | 21,824 | -2.16% | 0.000 | 0.006/0.011 | 2.983/3.039 | +1.9% | LOSS | tput -2.2%, p=0.000 |
| zinter2* | ZINTER 2 z:__rand_int__ z:__rand_int__ | 10/10 | 15,055 | 15,787 | +4.86% | 0.000 | 0.007/0.007 | 3.699/3.535 | -4.4% | WIN | tput +4.9%, p=0.000 |
| zrange100 | ZRANGE z:__rand_int__ 0 99 | 10/10 | 93,679 | 93,409 | -0.29% | 0.353 | 0.014/0.010 | 0.931/0.935 | +0.4% | NEUTRAL | |tput| < 2.0% or p=0.353 >= 0.01 |

VERDICT: LOSS (targets: zinter2)
