runs: pv-lczsal-1210-0522:zsal-r1, pv-lczsal-1210-0522:zsal-r2, pv-lczsal-1210-0522:zsal-r3, pv-lczsal-1210-0522:zsal-r4, pv-lczsal-1210-0522:zsal-r5, pv-lczsal-1210-0522:zsal-r6, pv-lczsal-1210-0522:zsal-r7, pv-lczsal-1210-0522:zsal-r8, pv-lczsal-1210-0522:zsal-r9, pv-lczsal-1210-0522:zsal-r10
base base ['6b4cbd814caf']  cand cand ['1762699a61d2']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 22,996 | 23,146 | +0.65% | 0.247 | 0.049/0.020 | 2.891/2.867 | -0.8% | NEUTRAL | |tput| < 2.0% or p=0.247 >= 0.01 |
| zinter2* | ZINTER 2 z:__rand_int__ z:__rand_int__ | 10/10 | 16,130 | 19,689 | +22.07% | 0.000 | 0.045/0.039 | 3.463/2.883 | -16.7% | WIN | tput +22.1%, p=0.000 |
| zunion2* | ZUNION 2 z:__rand_int__ z:__rand_int__ | 10/10 | 2,653 | 2,895 | +9.14% | 0.005 | 0.036/0.047 | 19.239/17.679 | -8.1% | WIN | tput +9.1%, p=0.005 |
| zunionstore2* | ZUNIONSTORE zdst 2 z:__rand_int__ z:__ra | 10/10 | 2,886 | 3,220 | +11.59% | 0.002 | 0.036/0.046 | 17.895/16.003 | -10.6% | WIN | tput +11.6%, p=0.002 |

VERDICT: WIN (targets: zinter2, zunion2, zunionstore2)
