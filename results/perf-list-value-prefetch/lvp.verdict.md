runs: pv-lvp-1209-0840:lvp-r1, pv-lvp-1209-0840:lvp-r2, pv-lvp-1209-0840:lvp-r3, pv-lvp-1209-0840:lvp-r4, pv-lvp-1209-0840:lvp-r5, pv-lvp-1209-0840:lvp-r6, pv-lvp-1209-0840:lvp-r7, pv-lvp-1209-0840:lvp-r8, pv-lvp-1209-0840:lvp-r9, pv-lvp-1209-0840:lvp-r10
base base ['c436cab4af62']  cand cand ['1da0c4df0960']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| hset | HSET h:__rand_int__ f:__rand_int__ __dat | 10/10 | 389,958 | 391,869 | +0.49% | 0.353 | 0.018/0.012 | 0.223/0.215 | -3.6% | NEUTRAL | |tput| < 2.0% or p=0.353 >= 0.01 |
| lpush* | LPUSH l:__rand_int__ __data__ | 10/10 | 522,791 | 532,819 | +1.92% | 0.052 | 0.043/0.018 | 0.531/0.459 | -13.6% | NEUTRAL | |tput| < 2.0% or p=0.052 >= 0.01 |
| lrange100 | LRANGE l:__rand_int__ 0 99 | 10/10 | 206,524 | 203,453 | -1.49% | 0.218 | 0.039/0.032 | 0.311/0.311 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.218 >= 0.01 |
| rpush* | RPUSH l:__rand_int__ __data__ | 10/10 | 543,583 | 543,376 | -0.04% | 0.739 | 0.015/0.020 | 0.443/0.443 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.739 >= 0.01 |
| sinter | SINTER s:__rand_int__ s:__rand_int__ | 10/10 | 21,784 | 22,195 | +1.89% | 0.043 | 0.011/0.013 | 2.751/2.715 | -1.3% | NEUTRAL | |tput| < 2.0% or p=0.043 >= 0.01 |

VERDICT: NEUTRAL (targets: lpush, rpush)
