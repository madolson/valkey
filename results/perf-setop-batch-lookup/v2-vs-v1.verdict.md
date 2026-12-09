runs: pv-setop-1209-0610:ab-r1, pv-setop-1209-0610:ab-r2, pv-setop-1209-0610:ab-r3, pv-setop-1209-0610:ab-r4, pv-setop-1209-0610:ab-r5
base cand ['7a973a5a3b92']  cand cand2 ['1c295548c234']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| hset | HSET h:__rand_int__ f:__rand_int__ __dat | 5/5 | 203,804 | 200,920 | -1.41% | 0.690 | 0.016/0.017 | 0.439/0.455 | +3.6% | NEUTRAL | |tput| < 2.0% or p=0.690 >= 0.01 |
| lrange100 | LRANGE l:__rand_int__ 0 99 | 5/5 | 142,633 | 139,980 | -1.86% | 0.222 | 0.018/0.016 | 0.583/0.615 | +5.5% | NEUTRAL | |tput| < 2.0% or p=0.222 >= 0.01 |
| sdiff* | SDIFF s:__rand_int__ s:__rand_int__ | 5/5 | 5,568 | 5,717 | +2.67% | 0.008 | 0.006/0.002 | 9.143/8.927 | -2.4% | WIN | tput +2.7%, p=0.008 |
| sinter* | SINTER s:__rand_int__ s:__rand_int__ | 5/5 | 18,453 | 21,359 | +15.75% | 0.008 | 0.010/0.012 | 3.007/2.647 | -12.0% | WIN | tput +15.7%, p=0.008 |
| sinter3* | SINTER s:__rand_int__ s:__rand_int__ s:_ | 5/5 | 17,745 | 20,937 | +17.99% | 0.008 | 0.014/0.013 | 3.151/2.719 | -13.7% | WIN | tput +18.0%, p=0.008 |
| sintercard* | SINTERCARD 2 s:__rand_int__ s:__rand_int | 5/5 | 19,002 | 22,234 | +17.01% | 0.008 | 0.011/0.009 | 2.935/2.551 | -13.1% | WIN | tput +17.0%, p=0.008 |
| smembers | SMEMBERS s:__rand_int__ | 5/5 | 24,408 | 23,520 | -3.64% | 0.008 | 0.008/0.008 | 2.727/2.823 | +3.5% | LOSS | tput -3.6%, p=0.008 |

VERDICT: LOSS (targets: sdiff, sinter, sinter3, sintercard)
