# zinter-lookup-no-alloc (HYPOTHESES.md row 72)

Branch `perf-zinter-lookup-no-alloc`, stacked on `perf-zset-bulk-load` (#280).
Base `b9ad9bdd230ac971a63341571d069164f7300edb` (#280 head), cand
`22e6eb1e2173c99ba62922c998187e49784a8de4` (code commit). No row 53/59 code. Plain builds.

## Pre-registration (written 2026-12-10 10:06 UTC, before zl-r1)

Run `pv-zila-1210-0952`. 10 rounds (brief), one discarded warm-up round `zl-w`, no extension, no
second A/B. Targets zinter2, zinterstore2, zunion2, zdiff2; controls smembers, zrange100.
zunionstore2 dropped for time (same code as zunion2 plus the store). Decision by verdict.py and
paired.py with HARNESS.md "Layout replication" (first measured round after 08:31 UTC). The A/B
starts automatically after the profiles (no manual go): the gate below is recorded, and a failed
gate would have made the verdict NEUTRAL without reading the A/B.
