runs: pv-zpc-1210-1406:zl-r1, pv-zpc-1210-1406:zl-r2, pv-zpc-1210-1406:zl-r3, pv-zpc-1210-1406:zl-r4, pv-zpc-1210-1406:zl-r5, pv-zpc-1210-1406:zl-r6, pv-zpc-1210-1406:zl-r7, pv-zpc-1210-1406:zl-r8, pv-zpc-1210-1406:zl-r9, pv-zpc-1210-1406:zl-r10
base base ['1f19559c9d82']  cand cand ['c7218cddcbdf']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 21,650 | 22,014 | +1.68% | 0.739 | 0.037/0.032 | 3.039/2.987 | -1.7% | NEUTRAL | |tput| < 2.0% or p=0.739 >= 0.01 |
| zdiff2* | ZDIFF 2 z:__rand_int__ z:__rand_int__ | 10/10 | 5,717 | 5,912 | +3.41% | 0.052 | 0.026/0.029 | 9.103/8.851 | -2.8% | NEUTRAL | |tput| < 2.0% or p=0.052 >= 0.01 |
| zinter2* | ZINTER 2 z:__rand_int__ z:__rand_int__ | 10/10 | 18,723 | 20,946 | +11.87% | 0.000 | 0.025/0.025 | 2.963/2.679 | -9.6% | WIN | tput +11.9%, p=0.000 |
| zinterstore2* | ZINTERSTORE zdst 2 z:__rand_int__ z:__ra | 10/10 | 19,010 | 20,840 | +9.62% | 0.000 | 0.026/0.027 | 2.927/2.683 | -8.3% | WIN | tput +9.6%, p=0.000 |
| zrange100 | ZRANGE z:__rand_int__ 0 99 | 10/10 | 99,034 | 97,796 | -1.25% | 0.280 | 0.021/0.019 | 0.843/0.851 | +0.9% | NEUTRAL | |tput| < 2.0% or p=0.280 >= 0.01 |
| zunion2* | ZUNION 2 z:__rand_int__ z:__rand_int__ | 10/10 | 4,033 | 4,120 | +2.16% | 0.063 | 0.029/0.025 | 12.843/12.655 | -1.5% | NEUTRAL | |tput| < 2.0% or p=0.063 >= 0.01 |

VERDICT: WIN (targets: zdiff2, zinter2, zinterstore2, zunion2)
