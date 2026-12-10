runs: pv-zinap-1210-1201:zl-r1, pv-zinap-1210-1201:zl-r2, pv-zinap-1210-1201:zl-r3, pv-zinap-1210-1201:zl-r4, pv-zinap-1210-1201:zl-r5, pv-zinap-1210-1201:zl-r6, pv-zinap-1210-1201:zl-r7, pv-zinap-1210-1201:zl-r8, pv-zinap-1210-1201:zl-r9, pv-zinap-1210-1201:zl-r10
base base ['1e1c39446b31']  cand cand ['416e59764ac3']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 21,211 | 21,000 | -0.99% | 0.089 | 0.024/0.011 | 3.131/3.171 | +1.3% | NEUTRAL | |tput| < 2.0% or p=0.089 >= 0.01 |
| zdiff2* | ZDIFF 2 z:__rand_int__ z:__rand_int__ | 10/10 | 5,476 | 5,599 | +2.25% | 0.001 | 0.019/0.006 | 9.439/9.259 | -1.9% | WIN | tput +2.2%, p=0.001 |
| zinter2* | ZINTER 2 z:__rand_int__ z:__rand_int__ | 10/10 | 18,819 | 18,653 | -0.88% | 0.005 | 0.007/0.005 | 3.011/3.051 | +1.3% | NEUTRAL | |tput| < 2.0% or p=0.005 >= 0.01 |
| zinterstore2* | ZINTERSTORE zdst 2 z:__rand_int__ z:__ra | 10/10 | 18,720 | 18,635 | -0.45% | 0.075 | 0.010/0.009 | 3.019/3.035 | +0.5% | NEUTRAL | |tput| < 2.0% or p=0.075 >= 0.01 |
| zrange100 | ZRANGE z:__rand_int__ 0 99 | 10/10 | 96,845 | 96,727 | -0.12% | 0.971 | 0.009/0.014 | 0.903/0.907 | +0.4% | NEUTRAL | |tput| < 2.0% or p=0.971 >= 0.01 |
| zunion2* | ZUNION 2 z:__rand_int__ z:__rand_int__ | 10/10 | 3,747 | 3,901 | +4.12% | 0.002 | 0.020/0.003 | 13.767/13.275 | -3.6% | WIN | tput +4.1%, p=0.002 |

VERDICT: WIN (targets: zdiff2, zinter2, zinterstore2, zunion2)
