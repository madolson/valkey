runs: pv-srsf-1209-1106:srsf2-r1, pv-srsf-1209-1106:srsf2-r2, pv-srsf-1209-1106:srsf2-r3, pv-srsf-1209-1106:srsf2-r4, pv-srsf-1209-1106:srsf2-r5
base base ['c436cab4af62']  cand cand ['89a1975ac593']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| lpush | LPUSH l:__rand_int__ __data__ | 5/5 | 211,689 | 216,084 | +2.08% | 0.841 | 0.021/0.027 | 0.399/0.399 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.841 >= 0.01 |
| sdiff2* | SDIFF S:__rand_int__ S:__rand_int__ | 5/5 | 6,231 | 6,213 | -0.29% | 0.310 | 0.006/0.004 | 8.215/8.231 | +0.2% | NEUTRAL | |tput| < 2.0% or p=0.310 >= 0.01 |
| smembers | SMEMBERS S:__rand_int__ | 5/5 | 17,808 | 17,812 | +0.02% | 0.841 | 0.007/0.012 | 3.559/3.559 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.841 >= 0.01 |
| sunion2* | SUNION S:__rand_int__ S:__rand_int__ | 5/5 | 2,857 | 2,926 | +2.43% | 0.008 | 0.002/0.004 | 17.679/17.135 | -3.1% | WIN | tput +2.4%, p=0.008 |
| zinter2* | ZINTER 2 Z:__rand_int__ Z:__rand_int__ | 5/5 | 3,543 | 3,626 | +2.32% | 0.008 | 0.002/0.003 | 14.343/14.047 | -2.1% | WIN | tput +2.3%, p=0.008 |
| zunion2* | ZUNION 2 Z:__rand_int__ Z:__rand_int__ | 5/5 | 1,561 | 1,610 | +3.10% | 0.008 | 0.001/0.003 | 32.255/31.183 | -3.3% | WIN | tput +3.1%, p=0.008 |

VERDICT: WIN (targets: sdiff2, sunion2, zinter2, zunion2)
