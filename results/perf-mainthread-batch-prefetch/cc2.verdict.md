runs: pv-mtbp-1209-1018:cc2-r1, pv-mtbp-1209-1018:cc2-r2, pv-mtbp-1209-1018:cc2-r3, pv-mtbp-1209-1018:cc2-r4, pv-mtbp-1209-1018:cc2-r5, pv-mtbp-1209-1018:cc2-r6, pv-mtbp-1209-1018:cc2-r7, pv-mtbp-1209-1018:cc2-r8, pv-mtbp-1209-1018:cc2-r9, pv-mtbp-1209-1018:cc2-r10
base base ['c436cab4af62']  cand cand ['72ec4461abbf']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| big-4k* | totals | 10/10 | 194,670 | 210,289 | +8.02% | 0.000 | 0.017/0.022 | 0.774/0.714 | -7.8% | WIN | tput +8.0%, p=0.000 |
| mix-p1* | totals | 10/10 | 228,422 | 246,049 | +7.72% | 0.000 | 0.020/0.014 | 0.651/0.546 | -16.1% | WIN | tput +7.7%, p=0.000 |
| mix-p16 | totals | 10/10 | 1,211,889 | 1,206,423 | -0.45% | 0.631 | 0.012/0.030 | 1.482/1.482 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.631 >= 0.01 |

VERDICT: WIN (targets: big-4k, mix-p1)
