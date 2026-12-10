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

## Result: NEUTRAL

Aligned builds do not shrink the floor. Plain pair (a vs ap) floor 1.25%, aligned pair (b vs bp)
floor 1.92%. The rule needed the aligned floor under 0.63%. The flags themselves cost smembers
-5.0% (0/10, p=0.002) and zunion2 -1.1% to -2.1%: alignment is its own layout change, and a worse
one here. No HARNESS.md change proposed.

The 200 B pad also did not reproduce the effect it was meant to model: its largest plain offset was
smembers -1.25% (3/10, p=0.027), under the -2.6% to -4.1% seen between real builds
(pv-zsbp-1210-0229, pv-sundl-1209-1233). One pad is one sample of layout; real changes move
different code.

### paired.py (10 rounds, run pv-lc-1210-0523, files lc-r1..r10)

| workload | a vs ap (plain) | b vs bp (aligned) | a vs b (flags) | ap vs bp (flags) |
|---|---|---|---|---|
| smembers | -1.25%, 3/10, p=0.027 | -0.94%, 3/10, p=0.23 | **-4.97%, 0/10, p=0.002** | **-4.99%, 1/10, p=0.004** |
| sdiff | -0.62%, 3/10, p=0.084 | -1.92%, 4/10, p=0.49 | -1.07%, 3/10, p=0.065 | -1.50%, 3/10, p=0.28 |
| zunion2 | +0.70%, 8/10, p=0.32 | -0.63%, 4/10, p=0.56 | -1.13%, 2/10, p=0.027 | **-2.06%, 1/10, p=0.004** |
| hgetall | -0.10%, 5/10, p=0.70 | -1.75%, 2/10, p=0.23 | -2.40%, 4/10, p=0.13 | -2.14%, 3/10, p=0.16 |
| **floor (max abs)** | **1.25%** | **1.92%** | | |

Per-round log-ratio SD, plain / aligned: smembers 2.1% / 3.9%, sdiff 1.9% / 2.7%, zunion2 1.4% /
2.3%, hgetall 8.1% / 2.2% (plain hgetall has one outlier: ap r8 -21.6%, ap CoV 7.3%). Aligned pairs
are noisier per round on three of four workloads.

verdict.py: a vs ap NEUTRAL, b vs bp NEUTRAL (all workloads), a vs b LOSS (smembers -6.25%),
ap vs bp LOSS (smembers -6.91%). drift: none on all four. Full tables `lc.<x>-<y>.verdict.md`,
`lc.<x>-<y>.paired.md`.

### Run 2, pv-lczsal-1210-0522 (row 53, both aligned): context only

The pre-registration makes this context, since pv-lc is not WIN.

| workload | verdict.py | paired.py |
|---|---|---|
| smembers (control) | +0.65%, p=0.25, NEUTRAL | +1.22%, 7/10, p=0.11 |
| zinter2 | +22.07%, p<0.001, WIN | +21.87%, 10/10, p=0.002 |
| zunion2 | +9.14%, p=0.005, WIN | +8.90%, 10/10, p=0.002 |
| zunionstore2 | +11.59%, p=0.002, WIN | +11.22%, 10/10, p=0.002 |

Verdict as run: WIN, paired WIN (control 1.22% < half of 8.90%). Against pv-zsbp-1210-0229 (plain):
targets reproduce within 2.3 points; the control flips from -2.6% (0/10) to +1.2% (7/10). That
is what a layout offset looks like and what a real regression does not: inferred, from two runs.

### Commands

```bash
./run-lc.sh pv-lc-1210-0523          # up, setup 4 variants, lc-w, lc-r1..r10, collect, down
./run-zsal.sh pv-lczsal-1210-0522    # up, setup, zsal-w, ab.sh zsal 10, collect, down
bash -c 'for p in "a ap" "b bp" "a b" "ap bp"; do set -- $p
  verdict.py $(cat lc.files) --base $1 --cand $2; paired.py $(cat lc.files) --base $1 --cand $2; done'
verdict.py $(cat zsal.files) --targets zunion2,zinter2,zunionstore2
paired.py  $(cat zsal.files) --targets zunion2,zinter2,zunionstore2
```

### Correctness

- `make` plain and aligned, base and padded (desktop gcc 7.3): no warnings.
- `./runtest --clients 4 --baseport 23200 --single unit/type/list --single unit/type/set` on the
  padded aligned build: 412 ok, 0 err.
- Desktop layout check (`local/` in the stage results dir, gcc 7.3, not the EC2 binaries): aligned
  builds put 5471 of 7167 text symbols on 64 B boundaries (plain 1777); the pad moves later code by
  240 B plain, 256-320 B aligned. EC2 builds record the make flags in results.json
  `builds.*.valkey.make`.
