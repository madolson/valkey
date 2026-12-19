runs: pv-mtbfix2-1209-1820:cc-r1, pv-mtbfix2-1209-1820:cc-r2, pv-mtbfix2-1209-1820:cc-r3, pv-mtbfix2-1209-1820:cc-r4, pv-mtbfix2-1209-1820:cc-r5, pv-mtbfix2-1209-1820:cc-r6, pv-mtbfix2-1209-1820:cc-r7, pv-mtbfix2-1209-1820:cc-r8, pv-mtbfix2-1209-1820:cc-r9, pv-mtbfix2-1209-1820:cc-r10
base base ['c436cab4af62']  cand cand ['c1780a5cb585']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| big-4k* | totals | 10/10 | 201,363 | 213,727 | +6.14% | 0.000 | 0.010/0.017 | 0.720/0.688 | -4.4% | WIN | tput +6.1%, p=0.000 |
| mix-p1* | totals | 10/10 | 233,985 | 250,373 | +7.00% | 0.000 | 0.010/0.018 | 0.585/0.530 | -9.4% | WIN | tput +7.0%, p=0.000 |
| mix-p16 | totals | 10/10 | 1,285,794 | 1,274,853 | -0.85% | 0.105 | 0.009/0.006 | 1.400/1.409 | +0.6% | NEUTRAL | |tput| < 2.0% or p=0.105 >= 0.01 |

VERDICT: WIN (targets: big-4k, mix-p1)
