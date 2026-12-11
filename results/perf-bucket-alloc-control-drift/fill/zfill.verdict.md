runs: pv-bacdf-1211-2159:zfill-r1, pv-bacdf-1211-2159:zfill-r2, pv-bacdf-1211-2159:zfill-r3, pv-bacdf-1211-2159:zfill-r4, pv-bacdf-1211-2159:zfill-r5, pv-bacdf-1211-2159:zfill-r6, pv-bacdf-1211-2159:zfill-r7, pv-bacdf-1211-2159:zfill-r8, pv-bacdf-1211-2159:zfill-r9, pv-bacdf-1211-2159:zfill-r10
base base ['e0f56bca209b']  cand cand ['8165e4a084ab']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.195.amzn2023.x86_64 ami-0a2eca9ccbfc264a8; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.195.amzn2023.x86_64 ami-0a2eca9ccbfc264a8
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| reload | step-reload | 10/10 | 1 | 1 | +0.00% | 1.000 | 0.000/0.000 | 0.000/0.000 | +0.0% | NEUTRAL | |tput| < 2.0% or p=1.000 >= 0.01 |
| smembers-fill | SMEMBERS s:__rand_int__ | 10/10 | 24,038 | 24,416 | +1.57% | 0.005 | 0.008/0.012 | 2.791/2.747 | -1.6% | NEUTRAL | |tput| < 2.0% or p=0.005 >= 0.01 |
| smembers-reload | SMEMBERS s:__rand_int__ | 10/10 | 24,968 | 25,156 | +0.76% | 0.052 | 0.010/0.008 | 2.695/2.683 | -0.4% | NEUTRAL | |tput| < 2.0% or p=0.052 >= 0.01 |
| snap-fill | step-snap | 10/10 | 1 | 1 | +0.00% | 1.000 | 0.000/0.000 | 0.000/0.000 | +0.0% | NEUTRAL | |tput| < 2.0% or p=1.000 >= 0.01 |
| zrange100-fill* | ZRANGE z:__rand_int__ 0 99 | 10/10 | 92,566 | 91,524 | -1.13% | 0.436 | 0.029/0.031 | 0.931/0.931 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.436 >= 0.01 |
| zrange100-reload* | ZRANGE z:__rand_int__ 0 99 | 10/10 | 147,506 | 146,804 | -0.48% | 0.853 | 0.018/0.027 | 0.611/0.607 | -0.7% | NEUTRAL | |tput| < 2.0% or p=0.853 >= 0.01 |

VERDICT: NEUTRAL (targets: zrange100-fill, zrange100-reload)
