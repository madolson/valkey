runs: pv-saks-ab-1210-0532:saksab-r1, pv-saks-ab-1210-0532:saksab-r2, pv-saks-ab-1210-0532:saksab-r3, pv-saks-ab-1210-0532:saksab-r4, pv-saks-ab-1210-0532:saksab-r5, pv-saks-ab-1210-0532:saksab-r6, pv-saks-ab-1210-0532:saksab-r7, pv-saks-ab-1210-0532:saksab-r8, pv-saks-ab-1210-0532:saksab-r9, pv-saks-ab-1210-0532:saksab-r10
base base ['d7c7f0a3c2e9']  cand cand ['c528259625de']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| big-4k | totals | 10/10 | 177,213 | 178,977 | +1.00% | 0.123 | 0.020/0.014 | 0.843/0.829 | -1.7% | NEUTRAL | |tput| < 2.0% or p=0.123 >= 0.01 |
| mix-p16* | totals | 10/10 | 1,234,043 | 1,256,858 | +1.85% | 0.000 | 0.004/0.005 | 1.454/1.425 | -2.0% | NEUTRAL | |tput| < 2.0% or p=0.000 >= 0.01 |
| mix50-p16* | totals | 10/10 | 1,076,347 | 1,149,879 | +6.83% | 0.000 | 0.008/0.006 | 1.634/1.540 | -5.8% | WIN | tput +6.8%, p=0.000 |

VERDICT: WIN (targets: mix-p16, mix50-p16)
