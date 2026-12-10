runs: pv-saks-b-1210-0532:saksb-r1, pv-saks-b-1210-0532:saksb-r2, pv-saks-b-1210-0532:saksb-r3, pv-saks-b-1210-0532:saksb-r4, pv-saks-b-1210-0532:saksb-r5, pv-saks-b-1210-0532:saksb-r6, pv-saks-b-1210-0532:saksb-r7, pv-saks-b-1210-0532:saksb-r8, pv-saks-b-1210-0532:saksb-r9, pv-saks-b-1210-0532:saksb-r10
base base ['d7c7f0a3c2e9']  cand cand ['bcbd114792a4']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-133.194.amzn2023.x86_64 ami-024353d98924e8cab
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| big-4k | totals | 10/10 | 188,618 | 189,996 | +0.73% | 0.315 | 0.014/0.017 | 0.819/0.806 | -1.5% | NEUTRAL | |tput| < 2.0% or p=0.315 >= 0.01 |
| mix-p16* | totals | 10/10 | 1,373,086 | 1,371,013 | -0.15% | 0.631 | 0.004/0.008 | 1.355/1.359 | +0.3% | NEUTRAL | |tput| < 2.0% or p=0.631 >= 0.01 |
| mix50-p16* | totals | 10/10 | 1,208,344 | 1,204,266 | -0.34% | 0.218 | 0.007/0.007 | 1.494/1.507 | +0.8% | NEUTRAL | |tput| < 2.0% or p=0.218 >= 0.01 |

VERDICT: NEUTRAL (targets: mix-p16, mix50-p16)
