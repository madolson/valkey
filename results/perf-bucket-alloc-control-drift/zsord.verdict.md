runs: pv-bacd-1211-1940:zsord-r10, pv-bacd-1211-1940:zsord-r1, pv-bacd-1211-1940:zsord-r2, pv-bacd-1211-1940:zsord-r3, pv-bacd-1211-1940:zsord-r4, pv-bacd-1211-1940:zsord-r5, pv-bacd-1211-1940:zsord-r6, pv-bacd-1211-1940:zsord-r7, pv-bacd-1211-1940:zsord-r8, pv-bacd-1211-1940:zsord-r9
base base ['e0f56bca209b']  cand cand ['8165e4a084ab']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.195.amzn2023.x86_64 ami-0a2eca9ccbfc264a8; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.195.amzn2023.x86_64 ami-0a2eca9ccbfc264a8
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 23,642 | 24,131 | +2.07% | 0.000 | 0.014/0.006 | 2.767/2.727 | -1.4% | WIN | tput +2.1%, p=0.000 |
| smembers-post | SMEMBERS s:__rand_int__ | 10/10 | 23,680 | 23,964 | +1.20% | 0.015 | 0.009/0.010 | 2.775/2.755 | -0.7% | NEUTRAL | |tput| < 2.0% or p=0.015 >= 0.01 |
| sunionstore2 | SUNIONSTORE sdst 2 s:__rand_int__ s:__ra | 10/10 | 3,473 | 3,769 | +8.54% | 0.000 | 0.003/0.006 | 14.875/13.851 | -6.9% | WIN | tput +8.5%, p=0.000 |
| zrange100* | ZRANGE z:__rand_int__ 0 99 | 10/10 | 80,167 | 85,179 | +6.25% | 0.000 | 0.030/0.020 | 0.983/0.947 | -3.7% | WIN | tput +6.3%, p=0.000 |
| zrange100-post* | ZRANGE z:__rand_int__ 0 99 | 10/10 | 80,038 | 83,933 | +4.87% | 0.000 | 0.031/0.013 | 0.999/0.951 | -4.8% | WIN | tput +4.9%, p=0.000 |
| zunion2 | ZUNION 2 z:__rand_int__ z:__rand_int__ | 10/10 | 2,725 | 2,798 | +2.66% | 0.000 | 0.005/0.003 | 18.767/18.263 | -2.7% | WIN | tput +2.7%, p=0.000 |
| zunionstore2 | ZUNIONSTORE zdst 2 z:__rand_int__ z:__ra | 10/10 | 2,959 | 3,043 | +2.84% | 0.000 | 0.003/0.002 | 17.383/16.935 | -2.6% | WIN | tput +2.8%, p=0.000 |

VERDICT: WIN (targets: zrange100, zrange100-post)
