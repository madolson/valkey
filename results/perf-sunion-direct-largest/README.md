# perf-sunion-direct-largest: WIN (v2 direct-largest), v1 presize-sum LOSS

Stacks on madolson/valkey#270 (`perf-sunion-borrow`, code commit 83b4f9176). Two follow-ups, each
one commit on 83b4f9176, measured as separate variants against it on the same hosts:

- **v2 direct-largest** (`perf-sunion-direct-largest`, dfe1f2a3b): reply the largest input's
  members directly (deferred set length); for the other inputs, emit members absent from the
  largest input (lookup) and from a temp table of the other inputs' members already emitted. The
  last of the other inputs is looked up only, never inserted, so the 2-set case does no inserts.
- **v1 presize-sum** (`perf-sunion-presize-sum`, ccef285b7): presize the temp table to the sum of
  input sizes, capped at 2x the largest.

Verdict (verdict.py, 10 rounds, 3 variants, order rotated per round, targets sunion and sunion3):
v2 is a WIN (sunion +104.4%, sunion3 +58.8%, controls NEUTRAL). v1 is a LOSS by rule: its targets
win (+22.4%, +20.7%) but the smembers control is -4.06% at p<0.001. SMEMBERS runs
`sinterCommand`, which v1 does not touch; v1's smembers was below base in all 10 rounds while v2's
was not. Inferred: code layout, not measured.

## Run

- Run id `pv-sundl-1209-1233`, benches `sdl-r1..sdl-r10`, `prof`. c7i.4xlarge server / c7i.8xlarge
  loadgen, us-west-2a, AMI ami-06c835a3034dd8168, kernel 6.18.65-130.183.amzn2023, no drift.
- Tool: valkey-benchmark. Spec `pv-dt-sunion-dl.yaml` (copy here; `docs/specs/`): the
  pv-dt-sunion-borrow subset (sunion, sdiff, smembers, fill_dt.py: 4000 sets x 1000 members)
  plus `sunion3` (SUNION of 3 random sets). 5 s warmup, 30 s measured.
- 10 rounds decided before the run: v1's expected +3-8% was near sunion's MDE (HARNESS.md).
- Driver: `run-sdl.sh pv-sundl-1209-1233 10` (here). Verdicts:
  `kit/bin/verdict.py pv-sundl-1209-1233/sdl-r*.results.json --base B --cand C --targets sunion,sunion3`,
  outputs in `pv-sundl-1209-1233/*.verdict.md`.
- Cost $3.85 (vph cost).

## base (#270) vs cand2 (v2 direct-largest): WIN

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| sdiff | SDIFF s:__rand_int__ s:__rand_int__ | 10/10 | 5,854 | 5,952 | +1.67% | 0.003 | 0.005/0.028 | 8.783/8.607 | -2.0% | NEUTRAL | |tput| < 2.0% or p=0.003 >= 0.01 |
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 25,344 | 25,198 | -0.58% | 0.739 | 0.011/0.011 | 2.647/2.655 | +0.3% | NEUTRAL | |tput| < 2.0% or p=0.739 >= 0.01 |
| sunion* | SUNION s:__rand_int__ s:__rand_int__ | 10/10 | 5,354 | 10,946 | +104.45% | 0.000 | 0.004/0.022 | 9.351/4.923 | -47.4% | WIN | tput +104.4%, p=0.000 |
| sunion3* | SUNION s:__rand_int__ s:__rand_int__ s:_ | 10/10 | 3,637 | 5,777 | +58.82% | 0.000 | 0.003/0.020 | 13.807/8.591 | -37.8% | WIN | tput +58.8%, p=0.000 |

## base (#270) vs cand (v1 presize-sum): LOSS (smembers control)

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| sdiff | SDIFF s:__rand_int__ s:__rand_int__ | 10/10 | 5,854 | 5,850 | -0.08% | 0.912 | 0.005/0.011 | 8.783/8.775 | -0.1% | NEUTRAL | |tput| < 2.0% or p=0.912 >= 0.01 |
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 25,344 | 24,314 | -4.06% | 0.000 | 0.011/0.010 | 2.647/2.747 | +3.8% | LOSS | tput -4.1%, p=0.000 |
| sunion* | SUNION s:__rand_int__ s:__rand_int__ | 10/10 | 5,354 | 6,554 | +22.41% | 0.000 | 0.004/0.003 | 9.351/7.651 | -18.2% | WIN | tput +22.4%, p=0.000 |
| sunion3* | SUNION s:__rand_int__ s:__rand_int__ s:_ | 10/10 | 3,637 | 4,391 | +20.72% | 0.000 | 0.003/0.003 | 13.807/11.327 | -18.0% | WIN | tput +20.7%, p=0.000 |

## cand (v1) vs cand2 (v2), context

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| sdiff | SDIFF s:__rand_int__ s:__rand_int__ | 10/10 | 5,850 | 5,952 | +1.75% | 0.011 | 0.011/0.028 | 8.775/8.607 | -1.9% | NEUTRAL | |tput| < 2.0% or p=0.011 >= 0.01 |
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 24,314 | 25,198 | +3.64% | 0.000 | 0.010/0.011 | 2.747/2.655 | -3.3% | WIN | tput +3.6%, p=0.000 |
| sunion* | SUNION s:__rand_int__ s:__rand_int__ | 10/10 | 6,554 | 10,946 | +67.01% | 0.000 | 0.003/0.022 | 7.651/4.923 | -35.7% | WIN | tput +67.0%, p=0.000 |
| sunion3* | SUNION s:__rand_int__ s:__rand_int__ s:_ | 10/10 | 4,391 | 5,777 | +31.56% | 0.000 | 0.003/0.020 | 11.327/8.591 | -24.2% | WIN | tput +31.6%, p=0.000 |

## Profile (bench `prof`, 60 s per variant, perf 30 s at +20 s)

Files: `perf/pv-sundl-1209-1233/prof-{base,cand,cand2}-{sunion,sunion3}.*`. Inclusive share of
main-thread samples:

| frame | base sunion | v1 sunion | v2 sunion | base sunion3 | v1 sunion3 | v2 sunion3 |
|---|---|---|---|---|---|---|
| hashtableAdd | 50.6% | 39.6% | 0.0% | 53.4% | 41.7% | 12.0% |
| rehashEntry | 8.4% | 0.0% | 0.0% | 8.5% | 0.0% | 0.0% |
| hashtableFind | 0.0% | 0.0% | 22.1% | 0.1% | 0.1% | 31.9% |
| hashtableNext | 26.0% | 32.2% | 28.5% | 23.6% | 29.9% | 21.3% |
| siphash | 14.7% | 11.1% | 9.7% | 14.6% | 11.5% | 16.4% |
| _addReplyPayloadToList | 1.9% | 2.8% | 12.3% | 3.0% | 4.1% | 7.9% |

v1 removes the rehash, as intended. v2 trades about 1000 inserts per 2-set call for about 1000
lookups into the largest set; the time left is the walk of the two source sets (hashtableNext)
and reply building. IPC 3.37 for v2 under sunion (`prof-cand2-sunion.stat.txt`).

## Correctness

- `make` (nice -j8) clean, no warnings, both branches. `clang-format` 18.1.8 applied.
- `./runtest --single unit/type/set --clients 4`: 122 ok, 0 failed, on both branches.
- Differential check `diff_sunion.py` (here): base (#270), v1 and v2 servers loaded with the same
  random data, 300 datasets x 5 SUNION queries: 1 to 6 keys, repeated and missing keys, hashtable,
  listpack and intset sets, long members. Each query compares SUNION in RESP2 (sorted, with
  duplicates checked) and RESP3 (`~` set type), and SUNIONSTORE + SMEMBERS, against a
  client-side union. 4500 checks, 0 mismatches; 220 queries had more than one distinct set and
  all hashtable inputs.
- `make test-unit` not run: no data-structure code changed.
