runs: pv-embpfiot-1209-1620:cciot80-r1, pv-embpfiot-1209-1620:cciot80-r2, pv-embpfiot-1209-1620:cciot80-r3, pv-embpfiot-1209-1620:cciot80-r4, pv-embpfiot-1209-1620:cciot80-r5, pv-embpfiot-1209-1620:cciot80-r6, pv-embpfiot-1209-1620:cciot80-r7, pv-embpfiot-1209-1620:cciot80-r8, pv-embpfiot-1209-1620:cciot80-r9, pv-embpfiot-1209-1620:cciot80-r10
base base ['dbd397114ab2']  cand cand ['88162e892690']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| big-4k | totals | 10/10 | 449,228 | 449,275 | +0.01% | 1.000 | 0.003/0.003 | 0.344/0.347 | +0.9% | NEUTRAL | |tput| < 2.0% or p=1.000 >= 0.01 |
| mix-p1* | totals | 10/10 | 536,760 | 543,889 | +1.33% | 0.123 | 0.019/0.014 | 0.240/0.238 | -0.8% | NEUTRAL | |tput| < 2.0% or p=0.123 >= 0.01 |
| mix-p16* | totals | 10/10 | 1,420,234 | 1,599,948 | +12.65% | 0.000 | 0.026/0.022 | 1.331/1.204 | -9.5% | WIN | tput +12.7%, p=0.000 |
| mix-p16-2x* | totals | 10/10 | 1,417,092 | 1,614,580 | +13.94% | 0.000 | 0.027/0.028 | 1.294/1.171 | -9.5% | WIN | tput +13.9%, p=0.000 |

VERDICT: WIN (targets: mix-p1, mix-p16, mix-p16-2x)
