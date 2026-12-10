runs: pv-zila-1210-0952:zl-r1, pv-zila-1210-0952:zl-r2, pv-zila-1210-0952:zl-r3, pv-zila-1210-0952:zl-r4, pv-zila-1210-0952:zl-r5, pv-zila-1210-0952:zl-r6, pv-zila-1210-0952:zl-r7, pv-zila-1210-0952:zl-r8, pv-zila-1210-0952:zl-r9, pv-zila-1210-0952:zl-r10
base base ['b9ad9bdd230a']  cand cand ['22e6eb1e2173']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 23,944 | 24,173 | +0.96% | 0.043 | 0.014/0.010 | 2.767/2.743 | -0.9% | NEUTRAL | |tput| < 2.0% or p=0.043 >= 0.01 |
| zdiff2* | ZDIFF 2 z:__rand_int__ z:__rand_int__ | 10/10 | 5,882 | 5,804 | -1.33% | 0.000 | 0.005/0.005 | 8.759/8.871 | +1.3% | NEUTRAL | |tput| < 2.0% or p=0.000 >= 0.01 |
| zinter2* | ZINTER 2 z:__rand_int__ z:__rand_int__ | 10/10 | 17,446 | 17,796 | +2.00% | 0.000 | 0.007/0.004 | 3.175/3.127 | -1.5% | WIN | tput +2.0%, p=0.000 |
| zinterstore2* | ZINTERSTORE zdst 2 z:__rand_int__ z:__ra | 10/10 | 17,369 | 17,790 | +2.43% | 0.000 | 0.007/0.005 | 3.183/3.123 | -1.9% | WIN | tput +2.4%, p=0.000 |
| zrange100 | ZRANGE z:__rand_int__ 0 99 | 10/10 | 119,933 | 120,066 | +0.11% | 0.684 | 0.023/0.008 | 0.727/0.727 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.684 >= 0.01 |
| zunion2* | ZUNION 2 z:__rand_int__ z:__rand_int__ | 10/10 | 3,848 | 4,069 | +5.76% | 0.000 | 0.010/0.005 | 13.335/12.559 | -5.8% | WIN | tput +5.8%, p=0.000 |

VERDICT: WIN (targets: zdiff2, zinter2, zinterstore2, zunion2)
