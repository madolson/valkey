runs: pv-smss-1209-1722:smss-r1, pv-smss-1209-1722:smss-r2, pv-smss-1209-1722:smss-r3, pv-smss-1209-1722:smss-r4, pv-smss-1209-1722:smss-r5, pv-smss-1209-1722:smss-r6, pv-smss-1209-1722:smss-r7, pv-smss-1209-1722:smss-r8, pv-smss-1209-1722:smss-r9, pv-smss-1209-1722:smss-r10
base base ['c98257dc3feb']  cand cand ['039c892e30a7']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 23,196 | 22,285 | -3.93% | 0.011 | 0.038/0.035 | 2.871/2.967 | +3.3% | NEUTRAL | |tput| < 2.0% or p=0.011 >= 0.01 |
| sunionstore* | SUNIONSTORE d s:__rand_int__ s:__rand_in | 10/10 | 4,414 | 4,423 | +0.19% | 0.436 | 0.022/0.029 | 11.995/11.959 | -0.3% | NEUTRAL | |tput| < 2.0% or p=0.436 >= 0.01 |
| sunionstore3* | SUNIONSTORE d s:__rand_int__ s:__rand_in | 10/10 | 3,225 | 3,265 | +1.24% | 0.280 | 0.027/0.032 | 16.487/16.331 | -0.9% | NEUTRAL | |tput| < 2.0% or p=0.280 >= 0.01 |

VERDICT: NEUTRAL (targets: sunionstore, sunionstore3)
