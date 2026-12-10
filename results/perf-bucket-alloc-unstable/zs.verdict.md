runs: pv-baun-1210-1755:zs-r1, pv-baun-1210-1755:zs-r2, pv-baun-1210-1755:zs-r3, pv-baun-1210-1755:zs-r4, pv-baun-1210-1755:zs-r5, pv-baun-1210-1755:zs-r6, pv-baun-1210-1755:zs-r7, pv-baun-1210-1755:zs-r8, pv-baun-1210-1755:zs-r9, pv-baun-1210-1755:zs-r10
base base ['e0f56bca209b']  cand cand ['8165e4a084ab']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 22,219 | 22,746 | +2.37% | 0.003 | 0.011/0.012 | 2.971/2.911 | -2.0% | WIN | tput +2.4%, p=0.003 |
| sunionstore2* | SUNIONSTORE sdst 2 s:__rand_int__ s:__ra | 10/10 | 3,273 | 3,649 | +11.48% | 0.000 | 0.004/0.004 | 15.935/14.443 | -9.4% | WIN | tput +11.5%, p=0.000 |
| zrange100 | ZRANGE z:__rand_int__ 0 99 | 10/10 | 75,836 | 80,670 | +6.37% | 0.000 | 0.017/0.007 | 1.055/1.007 | -4.5% | WIN | tput +6.4%, p=0.000 |
| zunion2* | ZUNION 2 z:__rand_int__ z:__rand_int__ | 10/10 | 2,615 | 2,695 | +3.08% | 0.000 | 0.004/0.005 | 19.583/19.095 | -2.5% | WIN | tput +3.1%, p=0.000 |
| zunionstore2* | ZUNIONSTORE zdst 2 z:__rand_int__ z:__ra | 10/10 | 2,841 | 2,944 | +3.62% | 0.000 | 0.004/0.004 | 18.287/17.719 | -3.1% | WIN | tput +3.6%, p=0.000 |

VERDICT: WIN (targets: sunionstore2, zunion2, zunionstore2)
