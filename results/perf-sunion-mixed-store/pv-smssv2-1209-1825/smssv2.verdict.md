runs: pv-smssv2-1209-1825:smssv2-r1, pv-smssv2-1209-1825:smssv2-r2, pv-smssv2-1209-1825:smssv2-r3, pv-smssv2-1209-1825:smssv2-r4, pv-smssv2-1209-1825:smssv2-r5, pv-smssv2-1209-1825:smssv2-r6, pv-smssv2-1209-1825:smssv2-r7, pv-smssv2-1209-1825:smssv2-r8, pv-smssv2-1209-1825:smssv2-r9, pv-smssv2-1209-1825:smssv2-r10
base base ['c98257dc3feb']  cand cand ['1c14bd44395b']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 21,329 | 20,799 | -2.48% | 0.000 | 0.010/0.008 | 3.111/3.179 | +2.2% | LOSS | tput -2.5%, p=0.000 |
| sunionstore* | SUNIONSTORE d s:__rand_int__ s:__rand_in | 10/10 | 4,116 | 4,874 | +18.42% | 0.000 | 0.006/0.019 | 12.947/11.087 | -14.4% | WIN | tput +18.4%, p=0.000 |
| sunionstore3* | SUNIONSTORE d s:__rand_int__ s:__rand_in | 10/10 | 2,991 | 3,335 | +11.49% | 0.000 | 0.004/0.003 | 17.695/16.303 | -7.9% | WIN | tput +11.5%, p=0.000 |

VERDICT: LOSS (targets: sunionstore, sunionstore3)
