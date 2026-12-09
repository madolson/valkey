runs: pv-mtbt39b-1209-1444:bt-r1-16, pv-mtbt39b-1209-1444:bt-r1-32, pv-mtbt39b-1209-1444:bt-r2-16, pv-mtbt39b-1209-1444:bt-r2-32, pv-mtbt39b-1209-1444:bt-r3-16, pv-mtbt39b-1209-1444:bt-r3-32, pv-mtbt39b-1209-1444:bt-r4-16, pv-mtbt39b-1209-1444:bt-r4-32, pv-mtbt39b-1209-1444:bt-r5-16, pv-mtbt39b-1209-1444:bt-r5-32, pv-mtbt39b-1209-1444:bt-r6-16, pv-mtbt39b-1209-1444:bt-r6-32, pv-mtbt39b-1209-1444:bt-r7-16, pv-mtbt39b-1209-1444:bt-r7-32, pv-mtbt39b-1209-1444:bt-r8-16, pv-mtbt39b-1209-1444:bt-r8-32, pv-mtbt39b-1209-1444:bt-r9-16, pv-mtbt39b-1209-1444:bt-r9-32, pv-mtbt39b-1209-1444:bt-r10-16, pv-mtbt39b-1209-1444:bt-r10-32
base base ['699e39a6a38f']  cand cand ['699e39a6a38f']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| big-4k* | totals | 10/10 | 213,234 | 213,860 | +0.29% | 0.912 | 0.031/0.025 | 0.710/0.708 | -0.3% | NEUTRAL | |tput| < 2.0% or p=0.912 >= 0.01 |
| mix-p1* | totals | 10/10 | 244,768 | 247,796 | +1.24% | 0.143 | 0.018/0.020 | 0.583/0.544 | -6.7% | NEUTRAL | |tput| < 2.0% or p=0.143 >= 0.01 |
| mix-p16 | totals | 10/10 | 1,236,816 | 1,235,704 | -0.09% | 0.971 | 0.040/0.012 | 1.454/1.449 | -0.3% | NEUTRAL | |tput| < 2.0% or p=0.971 >= 0.01 |

VERDICT: NEUTRAL (targets: big-4k, mix-p1)
