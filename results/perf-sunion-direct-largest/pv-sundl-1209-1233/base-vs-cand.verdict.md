runs: pv-sundl-1209-1233:sdl-r10, pv-sundl-1209-1233:sdl-r1, pv-sundl-1209-1233:sdl-r2, pv-sundl-1209-1233:sdl-r3, pv-sundl-1209-1233:sdl-r4, pv-sundl-1209-1233:sdl-r5, pv-sundl-1209-1233:sdl-r6, pv-sundl-1209-1233:sdl-r7, pv-sundl-1209-1233:sdl-r8, pv-sundl-1209-1233:sdl-r9
base base ['83b4f91764d1']  cand cand ['ccef285b7565']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| sdiff | SDIFF s:__rand_int__ s:__rand_int__ | 10/10 | 5,854 | 5,850 | -0.08% | 0.912 | 0.005/0.011 | 8.783/8.775 | -0.1% | NEUTRAL | |tput| < 2.0% or p=0.912 >= 0.01 |
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 25,344 | 24,314 | -4.06% | 0.000 | 0.011/0.010 | 2.647/2.747 | +3.8% | LOSS | tput -4.1%, p=0.000 |
| sunion* | SUNION s:__rand_int__ s:__rand_int__ | 10/10 | 5,354 | 6,554 | +22.41% | 0.000 | 0.004/0.003 | 9.351/7.651 | -18.2% | WIN | tput +22.4%, p=0.000 |
| sunion3* | SUNION s:__rand_int__ s:__rand_int__ s:_ | 10/10 | 3,637 | 4,391 | +20.72% | 0.000 | 0.003/0.003 | 13.807/11.327 | -18.0% | WIN | tput +20.7%, p=0.000 |

VERDICT: LOSS (targets: sunion, sunion3)
