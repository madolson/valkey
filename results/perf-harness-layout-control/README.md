# harness-layout-control (HYPOTHESES.md row 57)

## Pre-registration (written 2026-12-10 05:25 UTC, before any round of either run)

**Question.** Controls move 1.5-7% between builds on code a change does not touch (pv-zsbp-1210-0229
smembers -2.6% 0/10). Does building with `-falign-functions=64 -falign-loops=32` shrink that floor?

**Run 1, pv-lc** (`pv-lc.yaml`, driver `run-lc.sh`). One pair of hosts, four build variants:

| variant | source | build flags |
|---|---|---|
| a | `6b4cbd814caf9edc6b5ec5c61160c270412ecda3` (#277 head) | default |
| ap | `71ba11b32f8d2c8fe69fae9b3417ddd93e05340a` (a + 200 B unused `perfLayoutPad` in adlist.c) | default |
| b | as a | `SERVER_CFLAGS` and `SERVER_LDFLAGS` = `-falign-functions=64 -falign-loops=32` |
| bp | as ap | as b |

Flags go through vph's `build.variants.<v>.valkey.make` (make args); both compile and LTO link get
them (`src/Makefile:140-141`), the default `-O3 -flto=auto` stays. Workloads (valkey-benchmark,
50 conns, 4 threads, P1, 5 + 30 s): smembers, sdiff, zunion2, hgetall. Fill `fill_lc.py` =
`fill_zr.py` (4000 sets x 1000, 10000 BTREE zsets x 600) + `fill_dt.py` hashes (10000 x 600 x 64 B).
One discarded warm-up round `lc-w`, then **10 rounds** `lc-r1..r10` (fixed now; no extension).
Odd rounds `a,ap,b,bp`, even rounds `bp,b,ap,a`.

**Measure.** `paired.py lc-r*.results.json --base a --cand ap` (plain pair) and `--base b --cand bp`
(aligned pair). Per pair, floor = max over the four workloads of |paired median delta|.
verdict.py on the same files and pairs for CoV and host checks.

**Decision rule.**
- WIN: aligned floor < 0.5 x plain floor **and** aligned floor < 1.5%. Then the proposal is: every
  A/B builds both variants with those flags (HARNESS.md change proposed in result.md, not made here).
- INCONCLUSIVE: verdict.py INCONCLUSIVE (CoV or host drift) on either pair, or fewer than 10
  usable rounds.
- NEUTRAL: anything else (including a plain floor so small that it cannot halve meaningfully).
- Reported, not decisive: b vs a and bp vs ap (cost of the flags themselves).

**Run 2, pv-zsal** (`pv-zsal.yaml`, driver `run-zsal.sh`): the row 53 A/B again, both variants
aligned. base `6b4cbd81` (#277 head), cand `1762699a61d2b010c777958dde52fb8291d35022` (row 53 code).
Same fill, workloads, targets (zunion2, zinter2, zunionstore2) and control (smembers) as
pv-zsbp-1210-0229. Warm-up `zsal-w`, then 10 rounds, verdict.py + paired.py per HARNESS.md.
Launched in parallel with pv-lc on its own hosts because the two do not fit the timebox in
sequence; decided before seeing anything from pv-lc. Its verdict stands for row 53 only if pv-lc
is WIN (aligned builds adopted); otherwise it is reported as context.
