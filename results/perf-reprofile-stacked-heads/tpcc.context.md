runs: pv-rsh-1210-1401:tpcc-r1, pv-rsh-1210-1401:tpcc-r2, pv-rsh-1210-1401:tpcc-r3
base base ['e0f56bca209b']  cand cand ['1a9464558a74']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| mix-p1 | totals | 3/3 | 205,722 | 237,363 | +15.38% | 0.100 | 0.003/0.016 | 0.761/0.622 | -18.3% | INCONCLUSIVE | trials 3/3 < 5 |
| mix-p16 | totals | 3/3 | 1,088,405 | 1,244,366 | +14.33% | 0.100 | 0.011/0.002 | 1.646/1.490 | -9.5% | INCONCLUSIVE | trials 3/3 < 5 |

VERDICT: INCONCLUSIVE
