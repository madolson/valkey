# bacd-fill (HYPOTHESES.md row 93, bucket-alloc-fill-placement)

Question: row 92 (pv-bacd-1211-1940) showed cand `8165e4a08` (#290, memset instead of calloc for
bucket arrays up to 1 MB) beats base `e0f56bca2` on zrange100 by +6.25% on a fresh filled server,
same instr/op, 8-12% fewer cycles/op in ZRANGE's element-load stall. Is that (a) fill placement:
each zset's table grows through a chain of bucket arrays during fill, and calloc vs malloc+memset
moves the skiplist nodes and sds allocated between them; or (b) code/data layout of the binary?

## Pre-registration (committed before r1)

- Pair: base `e0f56bca209b86899bb434ba7bdc18821fd050eb`, cand `8165e4a084ab57bf9b11fc983fd7bb02c26bbd3a`
  (row 89 and 92's pair, built from madolson/valkey by SHA). No new code.
- Spec `pv-zfill.yaml` (copy of `../pv-zsord.yaml`): same topology, server config, durations
  (5 + 30 s), client shape and `fill_zr.py`. Per variant per round: restart, fill-zr, then in order
  `zrange100-fill`, `smembers-fill` (control), `snap-fill` (step), `reload` (step),
  `zrange100-reload`, `smembers-reload` (control).
- **Reload is DUMP/FLUSHALL SYNC/RESTORE, not DEBUG RELOAD.** The brief asked for
  `enable-debug-command yes`; `vph validate` refuses it ("benchmark.server.config may not set
  enable-debug-command; vph owns them", `spec.py:29`). `memstep.py reload` DUMPs all 14,000 keys
  (s:0..3999, then z:0..9999), runs `FLUSHALL SYNC`, and RESTOREs them in the same order. RESTORE
  calls `rdbLoadObject` (`src/cluster.c:275`), which presizes each zset's table once
  (`src/rdb.c:2328`), so after the step both variants' zset memory is laid out by the load path.
  Desktop check (quick check only): fill 556.6 MB, reload in 4.2 s, 522 MB after, encodings
  btree/hashtable preserved.
- Steps report `ops_per_sec 1.0`; their rows in verdict.py/paired.py are not measurements.
  `snap-fill` and `reload` print `INFO memory` and `MEMORY MALLOC-STATS` (raw.txt per round; the
  brief asked for once per variant, every round is cheap and keeps rounds identical).
- One discarded warm-up round `zfill-w`, then **10 rounds** `zfill-r1..r10` (ab.sh alternating
  order). Run id `pv-bacdf-<mmdd-hhmm>`, ttl 2.5 h. No profile bench (row 92 profiled the fill case;
  ttl). Driver `run.sh`.
- Decide with `verdict.py` and `paired.py` on all ten files,
  `--targets zrange100-fill,zrange100-reload`; the two targets are judged separately.

## Outcome rules (statistic: verdict.py median delta)

- `zrange100-fill` >= +3% and verdict.py WIN, and `zrange100-reload` verdict.py NEUTRAL: **(a) fill
  placement.** #290 must not claim ZRANGE; add one line saying so in its details fold.
- `zrange100-fill` and `zrange100-reload` both verdict.py WIN with delta >= +3%: **(b) layout, or a
  real effect that survives load.** Report it; #290 still does not claim ZRANGE unless a profile
  attributes it to the change.
- Anything else (including either target INCONCLUSIVE, a LOSS, or reload WIN under +3%): report as
  measured; INCONCLUSIVE if noise rules hit.
- Row verdict: explanation row. NEUTRAL if it decides (a) or (b), INCONCLUSIVE otherwise. Not WIN.

## Outcome (pv-bacdf-1211-2159): neither (a) nor (b). The fill gain did not reproduce on these hosts.

Up 21:59, warm-up `zfill-w` discarded, `zfill-r1..r10`, down 23:13 UTC. verdict.py drift: none.
`zrange100-fill` -1.13% (p=0.44, 3/10 paired), `zrange100-reload` -0.48% (p=0.85). Per the rules
above this is "anything else", so the row is INCONCLUSIVE. Noise rules did not hit (CoV <= 3.1%).

| workload | base ops/s | cand ops/s | delta | p | paired | cand>base | verdict |
|---|---|---|---|---|---|---|---|
| zrange100-fill (target) | 92,566 | 91,524 | -1.13% | 0.436 | -1.34% | 3/10 | NEUTRAL |
| zrange100-reload (target) | 147,506 | 146,804 | -0.48% | 0.853 | +0.67% | 6/10 | NEUTRAL |
| smembers-fill | 24,038 | 24,416 | +1.57% | 0.005 | +1.57% | 10/10 | NEUTRAL |
| smembers-reload | 24,968 | 25,156 | +0.76% | 0.052 | +0.75% | 7/10 | NEUTRAL |

Full tables: `zfill.verdict.md`, `zfill.paired.md` (the `reload` and `snap-fill` rows are steps, not
measurements).

What moved is base, not cand. Same SHAs, same fill, same first workload (zrange100 straight after
fill) as row 92:

| run | base zrange100 | cand zrange100 | delta |
|---|---|---|---|
| pv-bacd-1211-1940 (row 92) | 80,167 | 85,179 | +6.25% |
| pv-bacdf-1211-2159 (this) | 92,566 | 91,524 | -1.13% |

Hosts match on type, AMI, kernel, CPU model and THP. The loadgen's valkey-benchmark was built from
unstable `8c22b98c7` here and `dbae7fc85` in row 92; the only `valkey-benchmark.c` change between
them is `--precision 0` handling (#5011), which these args do not use. So the +6% was specific to the
host pairs of pv-baun-1210-1755 and pv-bacd-1211-1940 (two of three pairs). The cause is unknown:
physical placement or a host-specific front-end effect, inferred and not measured.

Memory after fill is the same for both variants (medians over 10 rounds: used_memory 556.9 MB,
allocator_active 584.8 MB, frag 27.5 MB both). After reload: 498.3 MB both, frag 0.3 MB,
3.13 s per reload. So calloc vs malloc+memset does not change heap shape measurably at this
granularity. Raw `INFO memory` and `MEMORY MALLOC-STATS` per round are in
`~/.vph/runs/pv-bacdf-1211-2159/results/zfill-r*/{base,cand}/{snap-fill,reload}/rep1/*/raw.txt`.

Reload raises zrange100 by about 59% for both variants (92.6k to 147.5k base). RESTORE lays each
skiplist out in score order; the fill interleaves 10,000 zsets 50 members at a time. ZRANGE on a
filled server is bound by element-load misses that come from fill order, for either variant.

#290: no edit. Its body already makes no ZRANGE claim (row 92), and this run gives no reason to add one.
