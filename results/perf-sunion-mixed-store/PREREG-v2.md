# Pre-registration: sunion-mixed-store v2 (written 2026-12-09 before launch)

v1 (931faf06, run pv-sms-1209-1710) was LOSS: targets +286%/+267%, but the must-not-lose
all-hashtable `sunion` read -2.72% (p=0.000, paired 0/10), with the untouched `smembers` control at
-1.59% (p=0.007). v1 rewrote the all-hashtable loop. v1's verdict stands and is not rerun.

v2 is a new candidate: #274's all-hashtable block is left byte-identical and the mixed-encoding case
gets its own block after it. New run on fresh hosts, base = #274 head c3942696, cand = v2,
same spec pv-dt-sms.yaml (sunionmix, sunionmix3 targets; sunion must-not-lose; smembers control),
1 discarded warm-up round + 10 rounds, verdict.py + paired.py. No extension, no further variant.
