# Pre-registration: row 48 sunionstore-copy-clean (written 2026-12-10 01:02 UTC before launch)

Retest of row 40 v2 on a binary without row 41 v1 code. Code: `git diff c98257dc3 d11dd64ab2eae7b0fdd6b7bf16f1ccf404a50f7b` touches only
src/hashtable.c/h (hashtableDuplicate, identical to 1c14bd44), src/unit/test_hashtable.cpp and the
SUNIONSTORE call in src/t_set.c.

- Base c98257dc3febf88189277a6108bc0e2c7f090651 (perf-sunion-mixed-store-presize), cand d11dd64ab2eae7b0fdd6b7bf16f1ccf404a50f7b.
- Fresh vph up, spec pv-dt-scc.yaml: targets sunionstore, sunionstore3; controls smembers, sdiff.
- 1 discarded warm-up round (scc-w) + 10 rounds (decided now; the brief fixes 10), alternating order.
- verdict.py + paired.py with --targets sunionstore,sunionstore3. No extension, no second A/B.
  A control loss is final.
- Path check before launch (desktop, not a decision): cand perf shows hashtableDuplicate 19.7%
  inclusive under SUNIONSTORE d s s; desktop rps base 4,436/4,989 vs cand 8,869/6,656 (busy desktop).
