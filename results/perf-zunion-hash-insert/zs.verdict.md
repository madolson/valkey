runs: pv-zhi-1210-0824:zs-r1, pv-zhi-1210-0824:zs-r2, pv-zhi-1210-0824:zs-r3, pv-zhi-1210-0824:zs-r4, pv-zhi-1210-0824:zs-r5, pv-zhi-1210-0824:zs-r6, pv-zhi-1210-0824:zs-r7, pv-zhi-1210-0824:zs-r8, pv-zhi-1210-0824:zs-r9, pv-zhi-1210-0824:zs-r10
base base ['b9ad9bdd230a']  cand cand ['40fda8d65bc7']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 21,135 | 21,072 | -0.30% | 0.971 | 0.012/0.010 | 3.091/3.095 | +0.1% | NEUTRAL | |tput| < 2.0% or p=0.971 >= 0.01 |
| zinter2 | ZINTER 2 z:__rand_int__ z:__rand_int__ | 10/10 | 16,129 | 16,237 | +0.67% | 0.143 | 0.009/0.006 | 3.451/3.423 | -0.8% | NEUTRAL | |tput| < 2.0% or p=0.143 >= 0.01 |
| zrange100 | ZRANGE z:__rand_int__ 0 99 | 10/10 | 113,447 | 112,716 | -0.64% | 0.247 | 0.019/0.009 | 0.783/0.795 | +1.5% | NEUTRAL | |tput| < 2.0% or p=0.247 >= 0.01 |
| zunion2* | ZUNION 2 z:__rand_int__ z:__rand_int__ | 10/10 | 3,440 | 3,853 | +12.00% | 0.000 | 0.004/0.004 | 14.779/13.443 | -9.0% | WIN | tput +12.0%, p=0.000 |
| zunionstore2* | ZUNIONSTORE zdst 2 z:__rand_int__ z:__ra | 10/10 | 3,911 | 4,405 | +12.65% | 0.000 | 0.008/0.008 | 13.203/11.943 | -9.5% | WIN | tput +12.6%, p=0.000 |

VERDICT: WIN (targets: zunion2, zunionstore2)
