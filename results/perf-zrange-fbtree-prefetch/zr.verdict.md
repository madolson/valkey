runs: pv-zrfp-1210-0107:zr-r1, pv-zrfp-1210-0107:zr-r2, pv-zrfp-1210-0107:zr-r3, pv-zrfp-1210-0107:zr-r4, pv-zrfp-1210-0107:zr-r5
base base ['5e7b7f02de25']  cand cand ['3790c1ee9396']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 5/5 | 21,711 | 23,261 | +7.14% | 0.008 | 0.015/0.024 | 3.039/2.863 | -5.8% | WIN | tput +7.1%, p=0.008 |
| zrange100* | ZRANGE z:__rand_int__ 0 99 | 5/5 | 78,487 | 105,952 | +34.99% | 0.008 | 0.051/0.036 | 1.007/0.823 | -18.3% | WIN | tput +35.0%, p=0.008 |
| zrange100ws* | ZRANGE z:__rand_int__ 0 99 WITHSCORES | 5/5 | 56,435 | 83,674 | +48.27% | 0.008 | 0.049/0.034 | 1.311/0.967 | -26.2% | WIN | tput +48.3%, p=0.008 |
| zrangebyscore100* | ZRANGEBYSCORE z:__rand_int__ 200 +inf LI | 5/5 | 66,775 | 87,356 | +30.82% | 0.008 | 0.023/0.031 | 1.135/0.951 | -16.2% | WIN | tput +30.8%, p=0.008 |

VERDICT: WIN (targets: zrange100, zrange100ws, zrangebyscore100)
