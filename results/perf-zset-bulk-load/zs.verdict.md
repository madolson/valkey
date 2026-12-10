runs: pv-zsbl-1210-0540:zs-r1, pv-zsbl-1210-0540:zs-r2, pv-zsbl-1210-0540:zs-r3, pv-zsbl-1210-0540:zs-r4, pv-zsbl-1210-0540:zs-r5, pv-zsbl-1210-0540:zs-r6, pv-zsbl-1210-0540:zs-r7, pv-zsbl-1210-0540:zs-r8, pv-zsbl-1210-0540:zs-r9, pv-zsbl-1210-0540:zs-r10
base base ['6b4cbd814caf']  cand cand ['85b8e4aac71e']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 25,063 | 24,236 | -3.30% | 0.015 | 0.033/0.014 | 2.655/2.735 | +3.0% | NEUTRAL | |tput| < 2.0% or p=0.015 >= 0.01 |
| zinter2* | ZINTER 2 z:__rand_int__ z:__rand_int__ | 10/10 | 17,293 | 17,439 | +0.84% | 0.043 | 0.015/0.008 | 3.223/3.195 | -0.9% | NEUTRAL | |tput| < 2.0% or p=0.043 >= 0.01 |
| zrange100 | ZRANGE z:__rand_int__ 0 99 | 10/10 | 119,528 | 119,858 | +0.28% | 0.739 | 0.024/0.009 | 0.719/0.719 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.739 >= 0.01 |
| zunion2* | ZUNION 2 z:__rand_int__ z:__rand_int__ | 10/10 | 2,769 | 3,876 | +39.95% | 0.000 | 0.019/0.018 | 18.351/13.171 | -28.2% | WIN | tput +40.0%, p=0.000 |
| zunionstore2* | ZUNIONSTORE zdst 2 z:__rand_int__ z:__ra | 10/10 | 3,019 | 4,365 | +44.61% | 0.000 | 0.018/0.008 | 16.983/11.799 | -30.5% | WIN | tput +44.6%, p=0.000 |

VERDICT: WIN (targets: zinter2, zunion2, zunionstore2)
