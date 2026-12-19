runs: pv-sundl-1209-1233:sdl-r10, pv-sundl-1209-1233:sdl-r1, pv-sundl-1209-1233:sdl-r2, pv-sundl-1209-1233:sdl-r3, pv-sundl-1209-1233:sdl-r4, pv-sundl-1209-1233:sdl-r5, pv-sundl-1209-1233:sdl-r6, pv-sundl-1209-1233:sdl-r7, pv-sundl-1209-1233:sdl-r8, pv-sundl-1209-1233:sdl-r9
base cand ['ccef285b7565']  cand cand2 ['dfe1f2a3bd0a']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| sdiff | SDIFF s:__rand_int__ s:__rand_int__ | 10/10 | 5,850 | 5,952 | +1.75% | 0.011 | 0.011/0.028 | 8.775/8.607 | -1.9% | NEUTRAL | |tput| < 2.0% or p=0.011 >= 0.01 |
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 24,314 | 25,198 | +3.64% | 0.000 | 0.010/0.011 | 2.747/2.655 | -3.3% | WIN | tput +3.6%, p=0.000 |
| sunion* | SUNION s:__rand_int__ s:__rand_int__ | 10/10 | 6,554 | 10,946 | +67.01% | 0.000 | 0.003/0.022 | 7.651/4.923 | -35.7% | WIN | tput +67.0%, p=0.000 |
| sunion3* | SUNION s:__rand_int__ s:__rand_int__ s:_ | 10/10 | 4,391 | 5,777 | +31.56% | 0.000 | 0.003/0.020 | 11.327/8.591 | -24.2% | WIN | tput +31.6%, p=0.000 |

VERDICT: WIN (targets: sunion, sunion3)
