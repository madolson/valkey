runs: pv-iotcp2-1209-0815:cc-r1, pv-iotcp2-1209-0815:cc-r2, pv-iotcp2-1209-0815:cc-r3, pv-iotcp2-1209-0815:cc-r4, pv-iotcp2-1209-0815:cc-r5
base base ['c436cab4af62']  cand cand ['7294bfe73763']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| mix-p1 | totals | 5/5 | 217,264 | 218,867 | +0.74% | 0.421 | 0.010/0.005 | 0.679/0.675 | -0.6% | NEUTRAL | |tput| < 2.0% or p=0.421 >= 0.01 |

VERDICT: NEUTRAL
