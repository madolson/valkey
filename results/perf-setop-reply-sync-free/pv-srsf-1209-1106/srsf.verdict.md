runs: pv-srsf-1209-1106:srsf-r1, pv-srsf-1209-1106:srsf-r2, pv-srsf-1209-1106:srsf-r3, pv-srsf-1209-1106:srsf-r4, pv-srsf-1209-1106:srsf-r5
base base ['c436cab4af62']  cand cand ['89a1975ac593']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| lpush | LPUSH l:__rand_int__ __data__ | 5/5 | 208,926 | 208,533 | -0.19% | 0.421 | 0.042/0.058 | 0.391/0.399 | +2.0% | NEUTRAL | |tput| < 2.0% or p=0.421 >= 0.01 |
| sdiff2* | SDIFF S:__rand_int__ S:__rand_int__ | 5/5 | 6,191 | 6,152 | -0.64% | 0.841 | 0.079/0.078 | 8.391/8.311 | -1.0% | NEUTRAL | |tput| < 2.0% or p=0.841 >= 0.01 |
| smembers | SMEMBERS S:__rand_int__ | 5/5 | 17,655 | 17,705 | +0.28% | 1.000 | 0.058/0.071 | 3.559/3.559 | +0.0% | NEUTRAL | |tput| < 2.0% or p=1.000 >= 0.01 |
| sunion2* | SUNION S:__rand_int__ S:__rand_int__ | 5/5 | 2,814 | 2,875 | +2.14% | 0.421 | 0.047/0.064 | 17.919/17.407 | -2.9% | NEUTRAL | |tput| < 2.0% or p=0.421 >= 0.01 |
| zinter2* | ZINTER 2 Z:__rand_int__ Z:__rand_int__ | 5/5 | 3,420 | 3,636 | +6.31% | 0.421 | 0.055/0.076 | 15.023/13.991 | -6.9% | NEUTRAL | |tput| < 2.0% or p=0.421 >= 0.01 |
| zunion2* | ZUNION 2 Z:__rand_int__ Z:__rand_int__ | 5/5 | 1,498 | 1,610 | +7.46% | 0.421 | 0.045/0.061 | 33.631/31.231 | -7.1% | NEUTRAL | |tput| < 2.0% or p=0.421 >= 0.01 |

VERDICT: NEUTRAL (targets: sdiff2, sunion2, zinter2, zunion2)
