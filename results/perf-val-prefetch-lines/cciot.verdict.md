runs: pv-pflines-1209-0558:cciot-r1, pv-pflines-1209-0558:cciot-r2, pv-pflines-1209-0558:cciot-r3, pv-pflines-1209-0558:cciot-r4, pv-pflines-1209-0558:cciot-r5
base base ['c436cab4af62']  cand cand ['5ed8e236a5b1']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| mix-p1 | totals | 5/5 | 501,342 | 506,599 | +1.05% | 0.548 | 0.011/0.018 | 0.246/0.245 | -0.4% | NEUTRAL | |tput| < 2.0% or p=0.548 >= 0.01 |
| mix-p16 | totals | 5/5 | 1,259,233 | 1,472,588 | +16.94% | 0.008 | 0.038/0.029 | 1.474/1.302 | -11.7% | WIN | tput +16.9%, p=0.008 |
| mix-p16-2x | totals | 5/5 | 1,252,050 | 1,483,211 | +18.46% | 0.008 | 0.028/0.035 | 1.449/1.269 | -12.4% | WIN | tput +18.5%, p=0.008 |

VERDICT: WIN (targets: mix-p1, mix-p16, mix-p16-2x)
