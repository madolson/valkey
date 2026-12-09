runs: pv-fbv3-1209-0928:fb3-r1, pv-fbv3-1209-0928:fb3-r2, pv-fbv3-1209-0928:fb3-r3, pv-fbv3-1209-0928:fb3-r4, pv-fbv3-1209-0928:fb3-r5
base cand ['57c847fb66a8']  cand cand2 ['cae67ca3fb27']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| hmget128* | HMGET H:__rand_int__ f:__rand_int__ f:__ | 5/5 | 48,439 | 48,898 | +0.95% | 0.151 | 0.014/0.004 | 1.447/1.447 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.151 >= 0.01 |
| hmget16-p16* | HMGET H:__rand_int__ f:__rand_int__ f:__ | 5/5 | 322,756 | 317,932 | -1.49% | 0.016 | 0.008/0.014 | 2.767/2.815 | +1.7% | NEUTRAL | |tput| < 2.0% or p=0.016 >= 0.01 |
| hmget8* | HMGET H:__rand_int__ f:__rand_int__ f:__ | 5/5 | 180,747 | 175,313 | -3.01% | 0.222 | 0.023/0.018 | 0.487/0.479 | -1.6% | NEUTRAL | |tput| < 2.0% or p=0.222 >= 0.01 |
| lpush | LPUSH l:__rand_int__ __data__ | 5/5 | 210,404 | 209,747 | -0.31% | 0.841 | 0.027/0.032 | 0.383/0.383 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.841 >= 0.01 |
| smismember128* | SMISMEMBER S:__rand_int__ m:__rand_int__ | 5/5 | 61,607 | 60,994 | -1.00% | 0.310 | 0.022/0.010 | 1.207/1.215 | +0.7% | NEUTRAL | |tput| < 2.0% or p=0.310 >= 0.01 |
| zmscore128* | ZMSCORE Z:__rand_int__ m:__rand_int__ m: | 5/5 | 53,862 | 53,652 | -0.39% | 0.548 | 0.009/0.008 | 1.343/1.343 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.548 >= 0.01 |
| zmscore16-p16* | ZMSCORE Z:__rand_int__ m:__rand_int__ m: | 5/5 | 360,912 | 355,108 | -1.61% | 0.056 | 0.010/0.016 | 2.487/2.527 | +1.6% | NEUTRAL | |tput| < 2.0% or p=0.056 >= 0.01 |

VERDICT: NEUTRAL (targets: hmget128, hmget16-p16, hmget8, smismember128, zmscore128, zmscore16-p16)
