# Pre-registration: row 40 v2 (written 2026-12-09 before launch)

Row 40 v1 (039c892e, run pv-smss-1209-1722) measured nothing: hashtableDuplicate returned NULL for
rehashing tables, and every 1000-member set built by SADD stays mid-rehash (rehash steps only on
writes; DEBUG HTSTATS-KEY on a desktop fill: 50 of 50 sets rehashing, e.g. 184 entries in table 0,
816 in table 1). The cand profile has 0 samples in hashtableDuplicate. Its verdict (targets NEUTRAL,
smembers control paired LOSS -4.6%) stands as recorded.

v2 copies a rehashing table with both tables and its rehash index. Desktop quick check (not a
decision, busy desktop): SUNIONSTORE d s s, 200 sets, base 3,298/3,046 rps vs cand 3,991/3,838.
New run on fresh hosts, base = perf-sunion-mixed-store-presize c98257dc, cand = v2, spec
pv-dt-smss.yaml (sunionstore, sunionstore3 targets; smembers control), 1 discarded warm-up round +
10 rounds, verdict.py + paired.py. No extension, no further variant.
