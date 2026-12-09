runs: pv-evum-1209-1455:cciot-r1, pv-evum-1209-1455:cciot-r2, pv-evum-1209-1455:cciot-r3, pv-evum-1209-1455:cciot-r4, pv-evum-1209-1455:cciot-r5, pv-evum-1209-1455:cciot-r6, pv-evum-1209-1455:cciot-r7, pv-evum-1209-1455:cciot-r8, pv-evum-1209-1455:cciot-r9, pv-evum-1209-1455:cciot-r10
base base ['c436cab4af62']  cand cand ['6e086d9ed64f']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| mix-p1* | totals | 10/10 | 512,487 | 516,482 | +0.78% | 0.739 | 0.021/0.018 | 0.245/0.243 | -0.6% | NEUTRAL | |tput| < 2.0% or p=0.739 >= 0.01 |
| mix-p16* | totals | 10/10 | 1,263,798 | 1,315,102 | +4.06% | 0.105 | 0.036/0.039 | 1.486/1.445 | -2.8% | NEUTRAL | |tput| < 2.0% or p=0.105 >= 0.01 |
| mix-p16-2x | totals | 10/10 | 1,245,099 | 1,326,740 | +6.56% | 0.011 | 0.035/0.039 | 1.474/1.396 | -5.3% | NEUTRAL | |tput| < 2.0% or p=0.011 >= 0.01 |

VERDICT: NEUTRAL (targets: mix-p1, mix-p16)
