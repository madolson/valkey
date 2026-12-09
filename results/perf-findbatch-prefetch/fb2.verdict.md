runs: pv-fbpf-1209-0741:fb2-r1, pv-fbpf-1209-0741:fb2-r2, pv-fbpf-1209-0741:fb2-r3, pv-fbpf-1209-0741:fb2-r4, pv-fbpf-1209-0741:fb2-r5
base base ['c436cab4af62']  cand cand ['57c847fb66a8']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| hmget128* | HMGET H:__rand_int__ f:__rand_int__ f:__ | 5/5 | 48,072 | 45,078 | -6.23% | 0.008 | 0.009/0.008 | 1.519/1.575 | +3.7% | LOSS | tput -6.2% <= -5.0% |
| hmget16-p16* | HMGET H:__rand_int__ f:__rand_int__ f:__ | 5/5 | 310,773 | 301,564 | -2.96% | 0.008 | 0.006/0.011 | 2.903/2.975 | +2.5% | LOSS | tput -3.0%, p=0.008 |
| lpush | LPUSH l:__rand_int__ __data__ | 5/5 | 197,931 | 199,905 | +1.00% | 0.841 | 0.028/0.039 | 0.439/0.431 | -1.8% | NEUTRAL | |tput| < 2.0% or p=0.841 >= 0.01 |
| smismember128* | SMISMEMBER S:__rand_int__ m:__rand_int__ | 5/5 | 54,622 | 56,299 | +3.07% | 0.008 | 0.011/0.008 | 1.383/1.343 | -2.9% | WIN | tput +3.1%, p=0.008 |
| smismember16-p16* | SMISMEMBER S:__rand_int__ m:__rand_int__ | 5/5 | 371,389 | 370,622 | -0.21% | 0.690 | 0.009/0.012 | 2.463/2.455 | -0.3% | NEUTRAL | |tput| < 2.0% or p=0.690 >= 0.01 |
| zmscore128* | ZMSCORE Z:__rand_int__ m:__rand_int__ m: | 5/5 | 49,937 | 49,867 | -0.14% | 0.548 | 0.007/0.011 | 1.479/1.479 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.548 >= 0.01 |
| zmscore16-p16* | ZMSCORE Z:__rand_int__ m:__rand_int__ m: | 5/5 | 336,824 | 332,878 | -1.17% | 0.008 | 0.005/0.011 | 2.663/2.703 | +1.5% | NEUTRAL | |tput| < 2.0% or p=0.008 >= 0.01 |

VERDICT: LOSS (targets: hmget128, hmget16-p16, smismember128, smismember16-p16, zmscore128, zmscore16-p16)
