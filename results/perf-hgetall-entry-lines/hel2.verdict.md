runs: pv-hel-1209-1054:hel2-r1, pv-hel-1209-1054:hel2-r2, pv-hel-1209-1054:hel2-r3, pv-hel-1209-1054:hel2-r4, pv-hel-1209-1054:hel2-r5
base base ['c436cab4af62']  cand cand2 ['3661f93158de']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| hgetall* | HGETALL h:__rand_int__ | 5/5 | 20,909 | 24,740 | +18.32% | 0.008 | 0.008/0.021 | 3.007/2.583 | -14.1% | WIN | tput +18.3%, p=0.008 |
| hkeys* | HKEYS h:__rand_int__ | 5/5 | 46,511 | 46,039 | -1.01% | 0.690 | 0.032/0.031 | 1.471/1.503 | +2.2% | NEUTRAL | |tput| < 2.0% or p=0.690 >= 0.01 |
| hvals* | HVALS h:__rand_int__ | 5/5 | 26,987 | 33,554 | +24.33% | 0.008 | 0.033/0.034 | 2.167/1.943 | -10.3% | WIN | tput +24.3%, p=0.008 |
| lpush | LPUSH l:__rand_int__ __data__ | 5/5 | 187,388 | 189,941 | +1.36% | 0.690 | 0.032/0.034 | 0.431/0.431 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.690 >= 0.01 |
| smembers | SMEMBERS s:__rand_int__ | 5/5 | 22,869 | 23,130 | +1.14% | 0.310 | 0.030/0.025 | 2.887/2.839 | -1.7% | NEUTRAL | |tput| < 2.0% or p=0.310 >= 0.01 |

VERDICT: WIN (targets: hgetall, hkeys, hvals)
