# sunionstore-copy-clean (HYPOTHESES.md row 48): WIN

Pre-registered retest of row 40 v2 (`hashtableDuplicate` for SUNIONSTORE) on a branch without row 41 v1 code
(`PREREG.md`). Targets win, both controls flat: the smembers loss in row 40 v2 (-2.5%, 0/10) did not reproduce.

- Branch `perf-sunionstore-copy-clean`, code commit `d11dd64ab2eae7b0fdd6b7bf16f1ccf404a50f7b`.
- Base `c98257dc3febf88189277a6108bc0e2c7f090651` (`perf-sunion-mixed-store-presize`: #274 + `src/t_set.c` hunk of valkey-io/valkey#5225).
- `git diff c98257dc3 d11dd64ab`: `src/hashtable.c` (+38), `src/hashtable.h` (+1), `src/unit/test_hashtable.cpp` (+77), `src/t_set.c` (+20).
  hashtable.c/h and the unit test are byte-identical to row 40 v2 (`1c14bd44`). t_set.c is rewritten for the base, which has no `largest`
  outside #274's SUNION block: the largest input is found only for SUNIONSTORE with a hashtable result.
- Run `pv-scc-1210-0103`, fresh hosts, spec `pv-dt-scc.yaml` (= `pv-dt-smss.yaml` + sdiff control), fill `fill_sms.py`.
- Design fixed before launch: 1 discarded warm-up round (`scc-w`) + **10 rounds**, alternating order, no extension.

## A/B (valkey-benchmark, 10 v 10)

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict |
|---|---|---|---|---|---|---|---|---|---|---|
| sdiff | SDIFF s s | 10/10 | 5,055 | 5,104 | +0.98% | 0.043 | 0.012/0.012 | 10.155/10.051 | -1.0% | NEUTRAL |
| smembers | SMEMBERS s | 10/10 | 21,403 | 21,168 | -1.10% | 0.089 | 0.009/0.011 | 3.043/3.055 | +0.4% | NEUTRAL |
| sunionstore* | SUNIONSTORE d s s | 10/10 | 4,082 | 4,780 | +17.12% | 0.000 | 0.010/0.015 | 12.955/11.147 | -14.0% | WIN |
| sunionstore3* | SUNIONSTORE d s s s | 10/10 | 2,919 | 3,284 | +12.49% | 0.000 | 0.019/0.011 | 17.815/16.367 | -8.1% | WIN |

VERDICT: WIN (targets: sunionstore, sunionstore3). Drift: none.

| workload | rounds | median ratio | cand>base | p (Wilcoxon) | verdict |
|---|---|---|---|---|---|
| sdiff | 10 | +1.06% | 8/10 | 0.0273 | NEUTRAL |
| smembers | 10 | -0.52% | 3/10 | 0.1055 | NEUTRAL |
| sunionstore (target) | 10 | +17.38% | 10/10 | 0.0020 | WIN |
| sunionstore3 (target) | 10 | +12.38% | 10/10 | 0.0020 | WIN |

paired verdict: WIN (controls 1.06% and 0.52%, under half the smaller target delta, 6.2%).

Full output `pv-scc-1210-0103/verdict.md`; results.json per round in `pv-scc-1210-0103/`.
Row 40 v2 for comparison (pv-smssv2-1209-1825, other hosts): +18.4% / +11.5%, smembers -2.48% (p=0.000).

## Profile (bench `prof`, 60 s, perf 30 s at +20 s, SUNIONSTORE d s s; `perf/pv-scc-1210-0103/`)

Inclusive % of main-thread samples:

| frame | base | cand |
|---|---|---|
| setTypeAddAux | 81.6% | 69.1% |
| hashtableDuplicate | 0 | 17.6% (setSdsDup 3.6%) |
| rehashStep* | 20.6% | 28.8% |
| rehashEntry | 12.1% | 15.6% |
| siphash | 10.4% | 10.2% |
| hashtableNext | 9.4% | 5.9% |
| smp_call_function_many_cond (TLB shootdown IPIs) | 8.3% | 2.7% |

IPC 2.27 to 2.33. bio_lazy_free (async free of the overwritten `d`) is 17.6% / 19.9% of all samples, off the main thread.
siphash does not drop: the copy keeps the source's table size, and adding the second set (~950 new members) grows it, so
`rehashStep` rehashes the copied members anyway (inferred from rehashStep 20.6% to 28.8%). The win is the skipped probe and
insert of the largest set's members, not their hashing.

## Commands

```bash
. ~/perf-valkey/kit/env.sh
~/perf-valkey/kit/bin/budget.sh 6.48   # OK: own(pv-*) $116.06 + $6.48 of $400; fleet rolling 24h $251.94 + $6.48 of $1000
results/perf-sunionstore-copy-clean/run-scc.sh pv-scc-1210-0103 10
bash -c 'kit/bin/verdict.py $(cat scc.files) --targets sunionstore,sunionstore3'
bash -c 'kit/bin/paired.py  $(cat scc.files) --targets sunionstore,sunionstore3'
```

## Correctness

- `make` (nice -j8): clean, no warnings. clang-format 18 (`~/.local/bin/clang-format`) on touched files.
- `make -C src test-unit` (GTEST from /usr/local): 991/991 passed, incl. HashtableTest.duplicate.
- `./runtest --clients 4 --baseport 23400 --single unit/type/set`: 122 passed, 0 failed.
- Differential `diff_sunion.py` (from perf-sunion-mixed-store), base c98257dc3 vs cand, 600 datasets: 6,600 checks, 1,448 hashtable-result
  stores with a hashtable largest input, 600 SUNIONSTORE-into-own-source, 0 mismatches (results and dst encoding).
- Path check before launch (desktop): cand perf, hashtableDuplicate 19.7% inclusive under SUNIONSTORE d s s.

## Spend

pv-scc-1210-0103: worst case $6.48 (3 h); `vph cost`: rolling 24h worst case $294.80 of $1000 after the run.
