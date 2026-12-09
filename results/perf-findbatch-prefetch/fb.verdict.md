runs: pv-fbpf-1209-0741:fb-r1, pv-fbpf-1209-0741:fb-r2, pv-fbpf-1209-0741:fb-r3, pv-fbpf-1209-0741:fb-r4, pv-fbpf-1209-0741:fb-r5
base base ['c436cab4af62']  cand cand ['57c847fb66a8']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| hmget16* | HMGET H:__rand_int__ f:__rand_int__ f:__ | 5/5 | 143,130 | 142,935 | -0.14% | 0.841 | 0.017/0.038 | 0.679/0.679 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.841 >= 0.01 |
| hmget8* | HMGET H:__rand_int__ f:__rand_int__ f:__ | 5/5 | 166,342 | 165,406 | -0.56% | 0.841 | 0.022/0.019 | 0.551/0.559 | +1.5% | NEUTRAL | |tput| < 2.0% or p=0.841 >= 0.01 |
| lpush | LPUSH l:__rand_int__ __data__ | 5/5 | 199,504 | 191,097 | -4.21% | 0.548 | 0.046/0.049 | 0.439/0.455 | +3.6% | NEUTRAL | |tput| < 2.0% or p=0.548 >= 0.01 |
| smismember16* | SMISMEMBER S:__rand_int__ m:__rand_int__ | 5/5 | 151,042 | 150,771 | -0.18% | 1.000 | 0.014/0.011 | 0.639/0.623 | -2.5% | NEUTRAL | |tput| < 2.0% or p=1.000 >= 0.01 |
| smismember8* | SMISMEMBER S:__rand_int__ m:__rand_int__ | 5/5 | 175,166 | 172,177 | -1.71% | 0.690 | 0.028/0.013 | 0.519/0.527 | +1.5% | NEUTRAL | |tput| < 2.0% or p=0.690 >= 0.01 |
| zmscore16* | ZMSCORE Z:__rand_int__ m:__rand_int__ m: | 5/5 | 144,311 | 145,191 | +0.61% | 1.000 | 0.025/0.018 | 0.679/0.671 | -1.2% | NEUTRAL | |tput| < 2.0% or p=1.000 >= 0.01 |
| zmscore8* | ZMSCORE Z:__rand_int__ m:__rand_int__ m: | 5/5 | 171,467 | 170,076 | -0.81% | 0.841 | 0.038/0.009 | 0.519/0.543 | +4.6% | NEUTRAL | |tput| < 2.0% or p=0.841 >= 0.01 |

VERDICT: NEUTRAL (targets: hmget16, hmget8, smismember16, smismember8, zmscore16, zmscore8)
