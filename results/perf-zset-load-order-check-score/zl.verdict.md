runs: pv-zlocs-1210-1159:zl-r1, pv-zlocs-1210-1159:zl-r2, pv-zlocs-1210-1159:zl-r3, pv-zlocs-1210-1159:zl-r4, pv-zlocs-1210-1159:zl-r5, pv-zlocs-1210-1159:zl-r6, pv-zlocs-1210-1159:zl-r7, pv-zlocs-1210-1159:zl-r8, pv-zlocs-1210-1159:zl-r9, pv-zlocs-1210-1159:zl-r10
base base ['c1c70c939d2e']  cand cand ['98a3793c1348']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| restore* | RESTORE zset REPLACE | 10/10 | 8,638 | 8,734 | +1.11% | 0.105 | 0.017/0.027 | 0.561/0.546 | -2.6% | NEUTRAL | |tput| < 2.0% or p=0.105 >= 0.01 |
| restore-ties* | RESTORE zset REPLACE | 10/10 | 8,423 | 8,335 | -1.04% | 0.247 | 0.034/0.025 | 0.576/0.580 | +0.7% | NEUTRAL | |tput| < 2.0% or p=0.247 >= 0.01 |
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 20,426 | 20,748 | +1.58% | 0.000 | 0.007/0.008 | 3.175/3.139 | -1.1% | NEUTRAL | |tput| < 2.0% or p=0.000 >= 0.01 |
| zrange100 | ZRANGE z:__rand_int__ 0 99 | 10/10 | 104,518 | 103,916 | -0.58% | 0.971 | 0.013/0.018 | 0.843/0.851 | +0.9% | NEUTRAL | |tput| < 2.0% or p=0.971 >= 0.01 |

VERDICT: NEUTRAL (targets: restore, restore-ties)
