runs: pv-hdb-1210-0206:hdb-r1, pv-hdb-1210-0206:hdb-r2, pv-hdb-1210-0206:hdb-r3, pv-hdb-1210-0206:hdb-r4, pv-hdb-1210-0206:hdb-r5, pv-hdb-1210-0206:hdb-r6, pv-hdb-1210-0206:hdb-r7, pv-hdb-1210-0206:hdb-r8, pv-hdb-1210-0206:hdb-r9, pv-hdb-1210-0206:hdb-r10
base base ['ef4d2d9224fd']  cand cand32 ['2fc6b43866a0']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| hgetall* | HGETALL h:__rand_int__ | 10/10 | 25,931 | 26,789 | +3.31% | 0.190 | 0.045/0.058 | 2.311/2.223 | -3.8% | NEUTRAL | |tput| < 2.0% or p=0.190 >= 0.01 |
| hkeys | HKEYS h:__rand_int__ | 10/10 | 50,626 | 53,110 | +4.91% | 0.063 | 0.052/0.047 | 1.327/1.259 | -5.1% | NEUTRAL | |tput| < 2.0% or p=0.063 >= 0.01 |
| hvals* | HVALS h:__rand_int__ | 10/10 | 35,977 | 36,349 | +1.03% | 0.280 | 0.035/0.033 | 1.875/1.959 | +4.5% | NEUTRAL | |tput| < 2.0% or p=0.280 >= 0.01 |
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 25,304 | 24,574 | -2.89% | 0.043 | 0.051/0.058 | 2.599/2.683 | +3.2% | NEUTRAL | |tput| < 2.0% or p=0.043 >= 0.01 |

VERDICT: NEUTRAL (targets: hgetall, hvals)
