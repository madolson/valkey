runs: pv-scc-1210-0103:scc-r1, pv-scc-1210-0103:scc-r2, pv-scc-1210-0103:scc-r3, pv-scc-1210-0103:scc-r4, pv-scc-1210-0103:scc-r5, pv-scc-1210-0103:scc-r6, pv-scc-1210-0103:scc-r7, pv-scc-1210-0103:scc-r8, pv-scc-1210-0103:scc-r9, pv-scc-1210-0103:scc-r10
base base ['c98257dc3feb']  cand cand ['d11dd64ab2ea']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| sdiff | SDIFF s:__rand_int__ s:__rand_int__ | 10/10 | 5,055 | 5,104 | +0.98% | 0.043 | 0.012/0.012 | 10.155/10.051 | -1.0% | NEUTRAL | |tput| < 2.0% or p=0.043 >= 0.01 |
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 21,403 | 21,168 | -1.10% | 0.089 | 0.009/0.011 | 3.043/3.055 | +0.4% | NEUTRAL | |tput| < 2.0% or p=0.089 >= 0.01 |
| sunionstore* | SUNIONSTORE d s:__rand_int__ s:__rand_in | 10/10 | 4,082 | 4,780 | +17.12% | 0.000 | 0.010/0.015 | 12.955/11.147 | -14.0% | WIN | tput +17.1%, p=0.000 |
| sunionstore3* | SUNIONSTORE d s:__rand_int__ s:__rand_in | 10/10 | 2,919 | 3,284 | +12.49% | 0.000 | 0.019/0.011 | 17.815/16.367 | -8.1% | WIN | tput +12.5%, p=0.000 |

VERDICT: WIN (targets: sunionstore, sunionstore3)

| workload | rounds | median ratio | cand>base | p (Wilcoxon) | verdict |
|---|---|---|---|---|---|
| sdiff | 10 | +1.06% | 8/10 | 0.0273 | NEUTRAL |
| smembers | 10 | -0.52% | 3/10 | 0.1055 | NEUTRAL |
| sunionstore (target) | 10 | +17.38% | 10/10 | 0.0020 | WIN |
| sunionstore3 (target) | 10 | +12.38% | 10/10 | 0.0020 | WIN |

paired verdict: WIN
