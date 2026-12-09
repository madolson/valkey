runs: pv-iotcp-1209-0606:cciot-r1, pv-iotcp-1209-0606:cciot-r2, pv-iotcp-1209-0606:cciot-r3, pv-iotcp-1209-0606:cciot-r4, pv-iotcp-1209-0606:cciot-r5, pv-iotcp-1209-0606:cciotb-r1, pv-iotcp-1209-0606:cciotb-r2, pv-iotcp-1209-0606:cciotb-r3, pv-iotcp-1209-0606:cciotb-r4, pv-iotcp-1209-0606:cciotb-r5
base base ['c436cab4af62']  cand cand ['7294bfe73763']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| mix-p1* | totals | 10/10 | 519,674 | 528,571 | +1.71% | 0.315 | 0.043/0.037 | 0.241/0.239 | -1.0% | NEUTRAL | |tput| < 2.0% or p=0.315 >= 0.01 |
| mix-p16* | totals | 10/10 | 1,327,338 | 1,337,097 | +0.74% | 0.280 | 0.142/0.121 | 1.396/1.367 | -2.0% | INCONCLUSIVE | tput CoV 0.142 > 0.1; p99 CoV 0.248 > 0.15 |
| mix-p16-2x | totals | 5/5 | 1,204,050 | 1,268,803 | +5.38% | 0.841 | 0.093/0.131 | 1.794/1.417 | -21.0% | INCONCLUSIVE | tput CoV 0.131 > 0.1; p99 CoV 0.260 > 0.15 |

VERDICT: INCONCLUSIVE (targets: mix-p1, mix-p16)
