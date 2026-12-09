runs: pv-evum-1209-1455:cc-r1, pv-evum-1209-1455:cc-r2, pv-evum-1209-1455:cc-r3, pv-evum-1209-1455:cc-r4, pv-evum-1209-1455:cc-r5
base base ['c436cab4af62']  cand cand ['6e086d9ed64f']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| mix-p1 | totals | 5/5 | 214,537 | 215,912 | +0.64% | 0.548 | 0.018/0.013 | 0.737/0.737 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.548 >= 0.01 |

VERDICT: NEUTRAL
