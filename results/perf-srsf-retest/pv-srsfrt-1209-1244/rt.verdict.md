runs: pv-srsfrt-1209-1244:rt-r1, pv-srsfrt-1209-1244:rt-r2, pv-srsfrt-1209-1244:rt-r3, pv-srsfrt-1209-1244:rt-r4, pv-srsfrt-1209-1244:rt-r5, pv-srsfrt-1209-1244:rt-r6, pv-srsfrt-1209-1244:rt-r7, pv-srsfrt-1209-1244:rt-r8, pv-srsfrt-1209-1244:rt-r9, pv-srsfrt-1209-1244:rt-r10
base base ['c436cab4af62']  cand cand ['89a1975ac593']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| lpush | LPUSH l:__rand_int__ __data__ | 10/10 | 193,156 | 192,479 | -0.35% | 0.912 | 0.062/0.033 | 0.435/0.439 | +0.9% | NEUTRAL | |tput| < 2.0% or p=0.912 >= 0.01 |
| sdiff2 | SDIFF S:__rand_int__ S:__rand_int__ | 10/10 | 5,785 | 5,685 | -1.72% | 0.043 | 0.033/0.035 | 8.915/8.987 | +0.8% | NEUTRAL | |tput| < 2.0% or p=0.043 >= 0.01 |
| smembers | SMEMBERS S:__rand_int__ | 10/10 | 17,048 | 16,934 | -0.67% | 0.684 | 0.054/0.048 | 3.631/3.679 | +1.3% | NEUTRAL | |tput| < 2.0% or p=0.684 >= 0.01 |
| sunion2* | SUNION S:__rand_int__ S:__rand_int__ | 10/10 | 2,781 | 2,800 | +0.69% | 0.165 | 0.040/0.033 | 18.199/17.943 | -1.4% | NEUTRAL | |tput| < 2.0% or p=0.165 >= 0.01 |
| zinter2* | ZINTER 2 Z:__rand_int__ Z:__rand_int__ | 10/10 | 3,353 | 3,412 | +1.74% | 0.105 | 0.031/0.032 | 15.219/14.959 | -1.7% | NEUTRAL | |tput| < 2.0% or p=0.105 >= 0.01 |
| zunion2* | ZUNION 2 Z:__rand_int__ Z:__rand_int__ | 10/10 | 1,513 | 1,563 | +3.26% | 0.105 | 0.030/0.033 | 33.327/32.199 | -3.4% | NEUTRAL | |tput| < 2.0% or p=0.105 >= 0.01 |

VERDICT: NEUTRAL (targets: sunion2, zinter2, zunion2)
