# Pre-registration (written 2026-12-10 05:45 UTC, before r1)

- Base `d7c7f0a3c2e982d61378e2bcb36f912c79b45104` (perf-embstr-value-prefetch head, #275).
- cand-ab `c528259625deeb6394ea33df446676d1276edd9b` (branch perf-string-alloc-known-size, on row 46's fa8e654), run pv-saks-ab-1210-0532.
- cand-b `bcbd114792a4c70ef384c20ff2b63138bdb5ab30` (branch perf-string-alloc-known-size-b, same commit cherry-picked on base), run pv-saks-b-1210-0532.
- Each judged against base on its own hosts. One discarded warm-up round, then 10 rounds (expected +2-4% on mix-p16, near its ~2% MDE).
- Targets mix-p16, mix50-p16; control big-4k. mix-p1 dropped: two 10-round runs with it do not fit the 4.5 h timebox (row 46 took 17 min/round with 4 workloads), and at pipeline 1 the SET rate is ~6x lower, so its effect would sit under its ~5% MDE.
- Two runs in parallel instead of one 3-variant run: 3 variants x 10 rounds would take ~3.5 h on one pair.
