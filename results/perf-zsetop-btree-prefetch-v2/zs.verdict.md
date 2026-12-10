runs: pv-zsbp2-1210-0837:zs-r1, pv-zsbp2-1210-0837:zs-r2, pv-zsbp2-1210-0837:zs-r3, pv-zsbp2-1210-0837:zs-r4, pv-zsbp2-1210-0837:zs-r5, pv-zsbp2-1210-0837:zs-r6, pv-zsbp2-1210-0837:zs-r7, pv-zsbp2-1210-0837:zs-r8, pv-zsbp2-1210-0837:zs-r9, pv-zsbp2-1210-0837:zs-r10
base base ['b9ad9bdd230a']  cand cand ['e1a4324d16ec']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 21,349 | 21,552 | +0.95% | 0.684 | 0.012/0.009 | 3.075/3.051 | -0.8% | NEUTRAL | |tput| < 2.0% or p=0.684 >= 0.01 |
| zinter2* | ZINTER 2 z:__rand_int__ z:__rand_int__ | 10/10 | 15,066 | 18,754 | +24.48% | 0.000 | 0.006/0.005 | 3.667/3.015 | -17.8% | WIN | tput +24.5%, p=0.000 |
| zrange100 | ZRANGE z:__rand_int__ 0 99 | 10/10 | 92,430 | 93,009 | +0.63% | 0.165 | 0.012/0.008 | 0.927/0.911 | -1.7% | NEUTRAL | |tput| < 2.0% or p=0.165 >= 0.01 |
| zunion2* | ZUNION 2 z:__rand_int__ z:__rand_int__ | 10/10 | 3,514 | 3,859 | +9.83% | 0.000 | 0.007/0.003 | 14.703/13.435 | -8.6% | WIN | tput +9.8%, p=0.000 |
| zunionstore2* | ZUNIONSTORE zdst 2 z:__rand_int__ z:__ra | 10/10 | 3,984 | 4,474 | +12.30% | 0.000 | 0.003/0.006 | 13.135/11.699 | -10.9% | WIN | tput +12.3%, p=0.000 |

VERDICT: WIN (targets: zinter2, zunion2, zunionstore2)
