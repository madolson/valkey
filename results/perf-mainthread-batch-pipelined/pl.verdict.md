runs: pv-mtbpl37-1209-1435:pl-r1, pv-mtbpl37-1209-1435:pl-r2, pv-mtbpl37-1209-1435:pl-r3, pv-mtbpl37-1209-1435:pl-r4, pv-mtbpl37-1209-1435:pl-r5, pv-mtbpl37-1209-1435:pl-r6, pv-mtbpl37-1209-1435:pl-r7, pv-mtbpl37-1209-1435:pl-r8, pv-mtbpl37-1209-1435:pl-r9, pv-mtbpl37-1209-1435:pl-r10
base base ['699e39a6a38f']  cand cand ['162bf8ff15d5']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| mix-p1 | totals | 10/10 | 242,394 | 242,155 | -0.10% | 0.971 | 0.025/0.020 | 0.567/0.579 | +2.1% | NEUTRAL | |tput| < 2.0% or p=0.971 >= 0.01 |
| mix-p16* | totals | 10/10 | 1,159,350 | 1,117,678 | -3.59% | 0.004 | 0.023/0.028 | 1.560/1.618 | +3.7% | LOSS | tput -3.6%, p=0.004 |

VERDICT: LOSS (targets: mix-p16)
