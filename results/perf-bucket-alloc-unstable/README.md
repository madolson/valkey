# perf-bucket-alloc-unstable (HYPOTHESES.md row 89)

Pre-registration, written before the first round.

- Base: upstream/unstable e0f56bca209b86899bb434ba7bdc18821fd050eb.
- Cand: base + 53ca2dcc0 cherry-picked (8165e4a084ab57bf9b11fc983fd7bb02c26bbd3a): hashtable bucket arrays up to 1 MB zeroed with memset instead of calloc.
- Spec: pv-zs.yaml (copy of results/perf-bucket-alloc-no-zero-purge/pv-zs.yaml, ttl 2.5 h). Driver run.sh: gate bench (perf stat madvise/page faults per variant on zunion2, zunionstore2, sunionstore2; cand profiled), discarded warm-up round zs-w, then **10 rounds** (decided up front: expected zunion2 gain on unstable alone is small, desktop flat; hard stop 20:40 UTC leaves room for 10 but not for an extension).
- Targets: sunionstore2, zunionstore2, zunion2. Controls: smembers, zrange100.
- Decision: verdict.py + paired.py over zs-r1..r10, `--targets sunionstore2,zunionstore2,zunion2`.
