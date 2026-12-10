runs: pv-mtbp-1209-1018:dt-r1, pv-mtbp-1209-1018:dt-r2, pv-mtbp-1209-1018:dt-r3, pv-mtbp-1209-1018:dt-r4, pv-mtbp-1209-1018:dt-r5
base base ['c436cab4af62']  cand cand ['72ec4461abbf']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| hset | HSET h:__rand_int__ f:__rand_int__ __dat | 5/5 | 196,722 | 211,310 | +7.42% | 0.032 | 0.032/0.023 | 0.463/0.431 | -6.9% | NEUTRAL | |tput| < 2.0% or p=0.032 >= 0.01 |
| lrange100 | LRANGE l:__rand_int__ 0 99 | 5/5 | 141,658 | 142,698 | +0.73% | 0.841 | 0.029/0.015 | 0.599/0.599 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.841 >= 0.01 |
| sinter | SINTER s:__rand_int__ s:__rand_int__ | 5/5 | 22,450 | 22,657 | +0.92% | 0.222 | 0.015/0.017 | 2.543/2.519 | -0.9% | NEUTRAL | |tput| < 2.0% or p=0.222 >= 0.01 |

VERDICT: NEUTRAL
