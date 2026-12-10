runs: pv-rsh-1210-1401:tpzl-r1, pv-rsh-1210-1401:tpzl-r2, pv-rsh-1210-1401:tpzl-r3
base base ['e0f56bca209b']  cand cand ['1a9464558a74']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| zinter2 | ZINTER 2 z:__rand_int__ z:__rand_int__ | 3/3 | 15,243 | 19,634 | +28.81% | 0.100 | 0.009/0.004 | 3.599/2.863 | -20.5% | INCONCLUSIVE | trials 3/3 < 5 |
| zrange100 | ZRANGE z:__rand_int__ 0 99 | 3/3 | 69,928 | 100,508 | +43.73% | 0.100 | 0.007/0.017 | 1.103/0.863 | -21.8% | INCONCLUSIVE | trials 3/3 < 5 |
| zunion2 | ZUNION 2 z:__rand_int__ z:__rand_int__ | 3/3 | 2,422 | 4,352 | +79.73% | 0.100 | 0.002/0.002 | 21.007/11.815 | -43.8% | INCONCLUSIVE | trials 3/3 < 5 |

VERDICT: INCONCLUSIVE
