runs: pv-hel-1209-1054:hel-r1, pv-hel-1209-1054:hel-r2, pv-hel-1209-1054:hel-r3, pv-hel-1209-1054:hel-r4, pv-hel-1209-1054:hel-r5
base base ['c436cab4af62']  cand cand ['6504a1edc884']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| hgetall* | HGETALL h:__rand_int__ | 5/5 | 20,385 | 23,564 | +15.59% | 0.008 | 0.011/0.029 | 3.071/2.695 | -12.2% | WIN | tput +15.6%, p=0.008 |
| hkeys* | HKEYS h:__rand_int__ | 5/5 | 47,004 | 45,279 | -3.67% | 0.095 | 0.027/0.037 | 1.471/1.535 | +4.4% | NEUTRAL | |tput| < 2.0% or p=0.095 >= 0.01 |
| hvals* | HVALS h:__rand_int__ | 5/5 | 27,278 | 33,328 | +22.18% | 0.008 | 0.030/0.024 | 2.159/1.951 | -9.6% | WIN | tput +22.2%, p=0.008 |
| lpush | LPUSH l:__rand_int__ __data__ | 5/5 | 188,459 | 192,519 | +2.15% | 0.421 | 0.031/0.027 | 0.431/0.439 | +1.9% | NEUTRAL | |tput| < 2.0% or p=0.421 >= 0.01 |
| smembers | SMEMBERS s:__rand_int__ | 5/5 | 22,136 | 22,296 | +0.72% | 0.841 | 0.029/0.046 | 2.967/2.967 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.841 >= 0.01 |

VERDICT: WIN (targets: hgetall, hkeys, hvals)
