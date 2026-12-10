runs: pv-fbtps-1210-1612:zl-r1, pv-fbtps-1210-1612:zl-r2, pv-fbtps-1210-1612:zl-r3, pv-fbtps-1210-1612:zl-r4, pv-fbtps-1210-1612:zl-r5, pv-fbtps-1210-1612:zl-r6, pv-fbtps-1210-1612:zl-r7, pv-fbtps-1210-1612:zl-r8, pv-fbtps-1210-1612:zl-r9, pv-fbtps-1210-1612:zl-r10
base base ['bc64a9ba31ad']  cand cand ['3f63fa8d5b80']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 20,258 | 20,536 | +1.37% | 0.315 | 0.013/0.019 | 3.183/3.111 | -2.3% | NEUTRAL | |tput| < 2.0% or p=0.315 >= 0.01 |
| zdiff2 | ZDIFF 2 z:__rand_int__ z:__rand_int__ | 10/10 | 5,540 | 5,484 | -1.02% | 0.190 | 0.009/0.022 | 9.307/9.383 | +0.8% | NEUTRAL | |tput| < 2.0% or p=0.190 >= 0.01 |
| zinter2* | ZINTER 2 z:__rand_int__ z:__rand_int__ | 10/10 | 20,118 | 20,729 | +3.04% | 0.000 | 0.005/0.010 | 2.847/2.779 | -2.4% | WIN | tput +3.0%, p=0.000 |
| zinterstore2 | ZINTERSTORE zdst 2 z:__rand_int__ z:__ra | 10/10 | 20,010 | 20,489 | +2.39% | 0.000 | 0.004/0.013 | 2.847/2.783 | -2.2% | WIN | tput +2.4%, p=0.000 |
| zrange100* | ZRANGE z:__rand_int__ 0 99 | 10/10 | 90,738 | 91,204 | +0.51% | 0.684 | 0.008/0.016 | 0.939/0.935 | -0.4% | NEUTRAL | |tput| < 2.0% or p=0.684 >= 0.01 |
| zunion2* | ZUNION 2 z:__rand_int__ z:__rand_int__ | 10/10 | 3,915 | 4,007 | +2.34% | 0.000 | 0.014/0.018 | 13.231/12.927 | -2.3% | WIN | tput +2.3%, p=0.000 |

VERDICT: WIN (targets: zinter2, zrange100, zunion2)
