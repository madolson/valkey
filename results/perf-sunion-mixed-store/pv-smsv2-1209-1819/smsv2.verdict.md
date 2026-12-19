runs: pv-smsv2-1209-1819:smsv2-r1, pv-smsv2-1209-1819:smsv2-r2, pv-smsv2-1209-1819:smsv2-r3, pv-smsv2-1209-1819:smsv2-r4, pv-smsv2-1209-1819:smsv2-r5, pv-smsv2-1209-1819:smsv2-r6, pv-smsv2-1209-1819:smsv2-r7, pv-smsv2-1209-1819:smsv2-r8, pv-smsv2-1209-1819:smsv2-r9, pv-smsv2-1209-1819:smsv2-r10
base base ['c3942696755f']  cand cand ['0c3438149cc3']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 25,234 | 24,985 | -0.99% | 0.105 | 0.010/0.009 | 2.659/2.671 | +0.5% | NEUTRAL | |tput| < 2.0% or p=0.105 >= 0.01 |
| sunion | SUNION s:__rand_int__ s:__rand_int__ | 10/10 | 10,899 | 10,978 | +0.73% | 0.023 | 0.005/0.007 | 4.735/4.663 | -1.5% | NEUTRAL | |tput| < 2.0% or p=0.023 >= 0.01 |
| sunionmix* | SUNION s:__rand_int__ t:__rand_int__ | 10/10 | 6,081 | 24,437 | +301.85% | 0.000 | 0.007/0.015 | 8.427/2.727 | -67.6% | WIN | tput +301.9%, p=0.000 |
| sunionmix3* | SUNION s:__rand_int__ t:__rand_int__ t:_ | 10/10 | 5,989 | 22,794 | +280.62% | 0.000 | 0.007/0.015 | 8.555/2.903 | -66.1% | WIN | tput +280.6%, p=0.000 |

VERDICT: WIN (targets: sunionmix, sunionmix3)
