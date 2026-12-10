runs: pv-sfks-1210-0102:sfks-r1, pv-sfks-1210-0102:sfks-r2, pv-sfks-1210-0102:sfks-r3, pv-sfks-1210-0102:sfks-r4, pv-sfks-1210-0102:sfks-r5, pv-sfks-1210-0102:sfks-r6, pv-sfks-1210-0102:sfks-r7, pv-sfks-1210-0102:sfks-r8, pv-sfks-1210-0102:sfks-r9, pv-sfks-1210-0102:sfks-r10
base base ['d7c7f0a3c2e9']  cand cand ['fa8e654062c5']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| big-4k | totals | 10/10 | 167,119 | 167,353 | +0.14% | 1.000 | 0.015/0.019 | 0.931/0.931 | +0.0% | NEUTRAL | |tput| < 2.0% or p=1.000 >= 0.01 |
| mix-p1* | totals | 10/10 | 209,396 | 211,896 | +1.19% | 0.481 | 0.020/0.019 | 0.749/0.741 | -1.1% | NEUTRAL | |tput| < 2.0% or p=0.481 >= 0.01 |
| mix-p16* | totals | 10/10 | 1,204,839 | 1,194,699 | -0.84% | 0.035 | 0.009/0.009 | 1.638/1.662 | +1.5% | NEUTRAL | |tput| < 2.0% or p=0.035 >= 0.01 |
| mix50-p16* | totals | 10/10 | 1,059,387 | 1,050,534 | -0.84% | 0.035 | 0.007/0.012 | 1.871/1.892 | +1.1% | NEUTRAL | |tput| < 2.0% or p=0.035 >= 0.01 |

VERDICT: NEUTRAL (targets: mix-p1, mix-p16, mix50-p16)
