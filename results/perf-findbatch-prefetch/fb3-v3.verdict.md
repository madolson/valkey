runs: pv-fbv3-1209-0928:fb3-r1, pv-fbv3-1209-0928:fb3-r2, pv-fbv3-1209-0928:fb3-r3, pv-fbv3-1209-0928:fb3-r4, pv-fbv3-1209-0928:fb3-r5
base base ['c436cab4af62']  cand cand2 ['cae67ca3fb27']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| hmget128* | HMGET H:__rand_int__ f:__rand_int__ f:__ | 5/5 | 52,357 | 48,898 | -6.61% | 0.008 | 0.010/0.004 | 1.375/1.447 | +5.2% | LOSS | tput -6.6% <= -5.0% |
| hmget16-p16* | HMGET H:__rand_int__ f:__rand_int__ f:__ | 5/5 | 340,620 | 317,932 | -6.66% | 0.008 | 0.006/0.014 | 2.639/2.815 | +6.7% | LOSS | tput -6.7% <= -5.0% |
| hmget8* | HMGET H:__rand_int__ f:__rand_int__ f:__ | 5/5 | 182,542 | 175,313 | -3.96% | 0.008 | 0.008/0.018 | 0.479/0.479 | +0.0% | LOSS | tput -4.0%, p=0.008 |
| lpush | LPUSH l:__rand_int__ __data__ | 5/5 | 213,695 | 209,747 | -1.85% | 0.841 | 0.029/0.032 | 0.399/0.383 | -4.0% | NEUTRAL | |tput| < 2.0% or p=0.841 >= 0.01 |
| smismember128* | SMISMEMBER S:__rand_int__ m:__rand_int__ | 5/5 | 60,904 | 60,994 | +0.15% | 1.000 | 0.008/0.010 | 1.215/1.215 | +0.0% | NEUTRAL | |tput| < 2.0% or p=1.000 >= 0.01 |
| zmscore128* | ZMSCORE Z:__rand_int__ m:__rand_int__ m: | 5/5 | 55,616 | 53,652 | -3.53% | 0.008 | 0.006/0.008 | 1.303/1.343 | +3.1% | LOSS | tput -3.5%, p=0.008 |
| zmscore16-p16* | ZMSCORE Z:__rand_int__ m:__rand_int__ m: | 5/5 | 374,376 | 355,108 | -5.15% | 0.008 | 0.001/0.016 | 2.415/2.527 | +4.6% | LOSS | tput -5.1% <= -5.0% |

VERDICT: LOSS (targets: hmget128, hmget16-p16, hmget8, smismember128, zmscore128, zmscore16-p16)
