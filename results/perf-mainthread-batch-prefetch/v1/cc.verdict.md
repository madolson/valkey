runs: pv-mtbp-1209-1018:cc-r1, pv-mtbp-1209-1018:cc-r2
base base ['c436cab4af62']  cand cand ['e5d2653d7e83']
hosts: loadgen0 c7i.8xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168; server0 c7i.4xlarge Intel(R) Xeon(R) Platinum 8488C 6.18.65-130.183.amzn2023.x86_64 ami-06c835a3034dd8168
drift: none
rule: WIN/LOSS at |tput| >= 2.0% and Mann-Whitney p < 0.01; LOSS also at tput <= -5.0% or p99 >= +10.0% (p < 0.01); INCONCLUSIVE at CoV > 0.1 tput / 0.15 p99

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| big-4k* | totals | 2/2 | 199,698 | 204,810 | +2.56% | 0.333 | 0.002/0.023 | 0.757/0.745 | -1.6% | INCONCLUSIVE | trials 2/2 < 5 |
| mix-p1* | totals | 2/2 | 221,082 | 244,483 | +10.58% | 0.333 | 0.056/0.001 | 0.686/0.565 | -17.6% | INCONCLUSIVE | trials 2/2 < 5 |
| mix-p16 | totals | 2/2 | 1,182,523 | 1,121,964 | -5.12% | 0.333 | 0.003/0.010 | 1.523/1.597 | +4.9% | INCONCLUSIVE | trials 2/2 < 5 |

VERDICT: INCONCLUSIVE (targets: big-4k, mix-p1)
