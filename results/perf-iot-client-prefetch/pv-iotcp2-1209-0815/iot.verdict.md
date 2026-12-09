runs: pv-iotcp2-1209-0815:cciot-r10, pv-iotcp2-1209-0815:cciot-r1, pv-iotcp2-1209-0815:cciot-r2, pv-iotcp2-1209-0815:cciot-r3, pv-iotcp2-1209-0815:cciot-r4, pv-iotcp2-1209-0815:cciot-r5, pv-iotcp2-1209-0815:cciot-r6, pv-iotcp2-1209-0815:cciot-r7, pv-iotcp2-1209-0815:cciot-r8, pv-iotcp2-1209-0815:cciot-r9
base base ['c436cab4af62']  cand cand ['7294bfe73763']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| mix-p1 | totals | 10/10 | 497,173 | 496,870 | -0.06% | 0.796 | 0.024/0.023 | 0.247/0.246 | -0.2% | NEUTRAL | |tput| < 2.0% or p=0.796 >= 0.01 |
| mix-p16 | totals | 10/10 | 1,249,991 | 1,285,621 | +2.85% | 0.218 | 0.058/0.065 | 1.490/1.445 | -3.1% | INCONCLUSIVE | p99 CoV 0.170 > 0.15 |

VERDICT: INCONCLUSIVE (targets: mix-p1, mix-p16)
