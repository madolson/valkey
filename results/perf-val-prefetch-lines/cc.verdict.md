runs: pv-pflines-1209-0558:cc-r1, pv-pflines-1209-0558:cc-r2, pv-pflines-1209-0558:cc-r3, pv-pflines-1209-0558:cc-r4, pv-pflines-1209-0558:cc-r5
base base ['c436cab4af62']  cand cand ['5ed8e236a5b1']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| big-4k | totals | 5/5 | 188,820 | 187,150 | -0.88% | 1.000 | 0.010/0.014 | 0.815/0.815 | +0.0% | NEUTRAL | |tput| < 2.0% or p=1.000 >= 0.01 |
| mix-p1 | totals | 5/5 | 218,971 | 219,551 | +0.26% | 0.310 | 0.015/0.009 | 0.708/0.704 | -0.6% | NEUTRAL | |tput| < 2.0% or p=0.310 >= 0.01 |
| mix-p16* | totals | 5/5 | 1,126,930 | 1,285,914 | +14.11% | 0.008 | 0.008/0.006 | 1.605/1.441 | -10.2% | WIN | tput +14.1%, p=0.008 |

VERDICT: WIN (targets: mix-p16)
