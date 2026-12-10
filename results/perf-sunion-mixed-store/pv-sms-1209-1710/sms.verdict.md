runs: pv-sms-1209-1710:sms-r1, pv-sms-1209-1710:sms-r2, pv-sms-1209-1710:sms-r3, pv-sms-1209-1710:sms-r4, pv-sms-1209-1710:sms-r5, pv-sms-1209-1710:sms-r6, pv-sms-1209-1710:sms-r7, pv-sms-1209-1710:sms-r8, pv-sms-1209-1710:sms-r9, pv-sms-1209-1710:sms-r10
base base ['c3942696755f']  cand cand ['931faf0627fc']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 24,012 | 23,630 | -1.59% | 0.007 | 0.010/0.005 | 2.759/2.799 | +1.4% | NEUTRAL | |tput| < 2.0% or p=0.007 >= 0.01 |
| sunion | SUNION s:__rand_int__ s:__rand_int__ | 10/10 | 10,393 | 10,111 | -2.72% | 0.000 | 0.011/0.008 | 4.871/4.987 | +2.4% | LOSS | tput -2.7%, p=0.000 |
| sunionmix* | SUNION s:__rand_int__ t:__rand_int__ | 10/10 | 5,886 | 22,708 | +285.77% | 0.000 | 0.009/0.009 | 8.683/2.903 | -66.6% | WIN | tput +285.8%, p=0.000 |
| sunionmix3* | SUNION s:__rand_int__ t:__rand_int__ t:_ | 10/10 | 5,821 | 21,355 | +266.85% | 0.000 | 0.008/0.010 | 8.779/3.071 | -65.0% | WIN | tput +266.8%, p=0.000 |

VERDICT: LOSS (targets: sunionmix, sunionmix3)
