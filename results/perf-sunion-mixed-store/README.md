# sunion-mixed-store (HYPOTHESES.md rows 41 and 40)

**Row 41: WIN** (v2, branch `perf-sunion-mixed-store-v2`, code commit 0c3438149cc386f527aa968354932ad6b36f3f6f).
**Row 40: LOSS** (smembers control -2.5%, 0/10 paired; targets +18.4% / +11.5%).

All numbers: valkey-benchmark, pv-dt server config, c7i.4xlarge server / c7i.8xlarge loadgen,
1 discarded warm-up round then **10 rounds decided before the first round** (no profile of the mixed shape
existed, so the brief's "5 if > 2x MDE" could not be shown; 10 for row 40 per brief). Alternating order
(`kit/bin/ab.sh`). Judged with `kit/bin/verdict.py` and `kit/bin/paired.py`. No extensions.

## Row 41: SUNION with a hashtable largest input and listpack/intset others

Base: #274 head `c3942696755f57052f1df671e96fa6a301f9f747` (perf-sunion-direct-largest, on #270, on
upstream/unstable c436cab4af62). Spec `pv-dt-sms.yaml` (copy in this dir), fill `fill_sms.py`: the pv-dt
4000 x 1000 sets `s:` (hashtable) plus 4000 sets `t:` of 20 members (listpack), same universe.
Targets sunionmix (`SUNION s t`), sunionmix3 (`SUNION s t t`); must-not-lose sunion (all hashtable); control smembers.

### v1 (931faf0627fc, branch perf-sunion-mixed-store): LOSS, run pv-sms-1209-1710

v1 generalized #274's loop (scratch sds per non-hashtable member, borrow or copy dedup) and so rewrote
the all-hashtable path too.

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 24,012 | 23,630 | -1.59% | 0.007 | 0.010/0.005 | 2.759/2.799 | +1.4% | NEUTRAL | |tput| < 2.0% or p=0.007 >= 0.01 |
| sunion | SUNION s:__rand_int__ s:__rand_int__ | 10/10 | 10,393 | 10,111 | -2.72% | 0.000 | 0.011/0.008 | 4.871/4.987 | +2.4% | LOSS | tput -2.7%, p=0.000 |
| sunionmix* | SUNION s:__rand_int__ t:__rand_int__ | 10/10 | 5,886 | 22,708 | +285.77% | 0.000 | 0.009/0.009 | 8.683/2.903 | -66.6% | WIN | tput +285.8%, p=0.000 |
| sunionmix3* | SUNION s:__rand_int__ t:__rand_int__ t:_ | 10/10 | 5,821 | 21,355 | +266.85% | 0.000 | 0.008/0.010 | 8.779/3.071 | -65.0% | WIN | tput +266.8%, p=0.000 |

| workload | rounds | median ratio | cand>base | p (Wilcoxon) | verdict |
|---|---|---|---|---|---|
| smembers | 10 | -1.63% | 2/10 | 0.0098 | NEUTRAL |
| sunion | 10 | -2.23% | 0/10 | 0.0020 | LOSS |
| sunionmix (target) | 10 | +286.28% | 10/10 | 0.0020 | WIN |
| sunionmix3 (target) | 10 | +267.31% | 10/10 | 0.0020 | WIN |

VERDICT LOSS: sunion -2.72% (p=0.000, paired 0/10), the must-not-lose workload. smembers (untouched code)
was -1.59% (p=0.007), so part of it is inferred code layout, but the rule is the rule. Not rerun.

### v2 (0c3438149cc3, branch perf-sunion-mixed-store-v2): WIN, run pv-smsv2-1209-1819

v2 leaves #274's all-hashtable block byte-identical and adds a separate block for "largest is a hashtable,
some other input is not". Pre-registered in `PREREG-v2.md` before launch, fresh hosts, base vs v2 only.

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 25,234 | 24,985 | -0.99% | 0.105 | 0.010/0.009 | 2.659/2.671 | +0.5% | NEUTRAL | |tput| < 2.0% or p=0.105 >= 0.01 |
| sunion | SUNION s:__rand_int__ s:__rand_int__ | 10/10 | 10,899 | 10,978 | +0.73% | 0.023 | 0.005/0.007 | 4.735/4.663 | -1.5% | NEUTRAL | |tput| < 2.0% or p=0.023 >= 0.01 |
| sunionmix* | SUNION s:__rand_int__ t:__rand_int__ | 10/10 | 6,081 | 24,437 | +301.85% | 0.000 | 0.007/0.015 | 8.427/2.727 | -67.6% | WIN | tput +301.9%, p=0.000 |
| sunionmix3* | SUNION s:__rand_int__ t:__rand_int__ t:_ | 10/10 | 5,989 | 22,794 | +280.62% | 0.000 | 0.007/0.015 | 8.555/2.903 | -66.1% | WIN | tput +280.6%, p=0.000 |

| workload | rounds | median ratio | cand>base | p (Wilcoxon) | verdict |
|---|---|---|---|---|---|
| smembers | 10 | -1.07% | 2/10 | 0.1602 | NEUTRAL |
| sunion | 10 | +0.90% | 7/10 | 0.0645 | NEUTRAL |
| sunionmix (target) | 10 | +301.56% | 10/10 | 0.0020 | WIN |
| sunionmix3 (target) | 10 | +277.89% | 10/10 | 0.0020 | WIN |

VERDICT WIN (verdict.py and paired.py). Controls flat: sunion +0.73% (p=0.023), smembers -0.99% (p=0.105).
Brief expected "tens of %"; measured about 4x because the base copies the 1000-member set into a temp
hashtable and async-frees it (12.5% of samples on bio_lazy_free).

Profile (bench `prof`, 60 s, perf 30 s at +20 s; `perf/pv-smsv2-1209-1819/`), inclusive shares:

| | base sunionmix | v2 sunionmix | base sunionmix3 | v2 sunionmix3 |
|---|---|---|---|---|
| setTypeAddAux | 62.0% | 0% | 61.0% | 0% |
| hashtableFind* | 47.6% | 1.5% | 47.0% | 4.3% |
| siphash | 9.7% | 0.5% | 10.2% | 1.3% |
| sds alloc | 12.6% | 0.1% | 12.0% | 1.0% |
| bio_lazy_free thread | 12.5% | 0% | 12.8% | 0% |
| hashtableNext | 11.2% | 31.4% | 11.8% | 29.0% |
| _addReply* | 4.7% | 32.9% | 5.0% | 32.2% |
| IPC | 2.70 | 3.24 | 2.69 | 3.22 |

v2's time is now the reply itself: sunionmix (24,437/s) runs at SMEMBERS speed (24,985/s).

## Row 40: SUNIONSTORE of hashtable sets

Read valkey-io/valkey#5225 (head 1fcf13780ead) first and applied its `src/t_set.c` hunk to both sides:
base = branch `perf-sunion-mixed-store-presize` c98257dc3feb (#274 + #5225). Candidate = branch
`perf-sunion-mixed-store`: #274 + row 41 v1 + #5225 + a new `hashtableDuplicate()` (`src/hashtable.c`,
35 lines): copy the largest input's bucket arrays, hash bits included, and `sdsdup` each member, so
the largest input's members are not hashed or probed; then add the other sets as before. Taken only when
#5225 already picked a hashtable result and the largest input is a hashtable, so the stored encoding is
unchanged. The claim beyond #5225 is the copy only. The cand also carries row 41 v1 code, which
SUNIONSTORE does not run.

Workload `pv-dt-smss.yaml`: `SUNIONSTORE d s:r s:r` and `SUNIONSTORE d s:r s:r s:r` into one
destination key `d`; smembers control. Overwriting `d` frees the old ~1,950-member set: with
`lazyfree-lazy-server-del yes` (default) that runs on bio_lazy_free, 17.3% (base) / 20.2% (cand) of all
samples, off the main thread.

### v1 (039c892e30a7): measured nothing, run pv-smss-1209-1722

v1 returned NULL for a rehashing table. Every 1000-member set built by SADD stays mid-rehash because
nothing but iteration touches it afterwards (desktop: `DEBUG HTSTATS-KEY` on 50 of 50 sets: 184 entries
in table 0, 816 in table 1; finds step rehashing, iterators do not). The cand profile has 0 samples in
hashtableDuplicate.

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 23,196 | 22,285 | -3.93% | 0.011 | 0.038/0.035 | 2.871/2.967 | +3.3% | NEUTRAL | |tput| < 2.0% or p=0.011 >= 0.01 |
| sunionstore* | SUNIONSTORE d s:__rand_int__ s:__rand_in | 10/10 | 4,414 | 4,423 | +0.19% | 0.436 | 0.022/0.029 | 11.995/11.959 | -0.3% | NEUTRAL | |tput| < 2.0% or p=0.436 >= 0.01 |
| sunionstore3* | SUNIONSTORE d s:__rand_int__ s:__rand_in | 10/10 | 3,225 | 3,265 | +1.24% | 0.280 | 0.027/0.032 | 16.487/16.331 | -0.9% | NEUTRAL | |tput| < 2.0% or p=0.280 >= 0.01 |

| workload | rounds | median ratio | cand>base | p (Wilcoxon) | verdict |
|---|---|---|---|---|---|
| smembers | 10 | -4.61% | 0/10 | 0.0020 | LOSS |
| sunionstore (target) | 10 | +0.24% | 6/10 | 0.4316 | NEUTRAL |
| sunionstore3 (target) | 10 | +0.86% | 7/10 | 0.3223 | NEUTRAL |

Recorded as LOSS (paired smembers -4.61%, 0/10, on code neither side changed).

### v2 (1c14bd44395b): LOSS, run pv-smssv2-1209-1825

v2 copies both tables and the rehash index. Pre-registered in `PREREG-row40-v2.md`, fresh hosts.

| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| smembers | SMEMBERS s:__rand_int__ | 10/10 | 21,329 | 20,799 | -2.48% | 0.000 | 0.010/0.008 | 3.111/3.179 | +2.2% | LOSS | tput -2.5%, p=0.000 |
| sunionstore* | SUNIONSTORE d s:__rand_int__ s:__rand_in | 10/10 | 4,116 | 4,874 | +18.42% | 0.000 | 0.006/0.019 | 12.947/11.087 | -14.4% | WIN | tput +18.4%, p=0.000 |
| sunionstore3* | SUNIONSTORE d s:__rand_int__ s:__rand_in | 10/10 | 2,991 | 3,335 | +11.49% | 0.000 | 0.004/0.003 | 17.695/16.303 | -7.9% | WIN | tput +11.5%, p=0.000 |

| workload | rounds | median ratio | cand>base | p (Wilcoxon) | verdict |
|---|---|---|---|---|---|
| smembers | 10 | -2.63% | 0/10 | 0.0020 | LOSS |
| sunionstore (target) | 10 | +18.99% | 10/10 | 0.0020 | WIN |
| sunionstore3 (target) | 10 | +11.50% | 10/10 | 0.0020 | WIN |

VERDICT LOSS on the smembers control (-2.48%, p=0.000, 0/10). SMEMBERS runs sinterCommand, which the
candidate does not touch; every candidate built from this branch read smembers lower (v1 row 41 -1.6%,
row 40 v1 -3.9%, row 40 v2 -2.5%) while v2 of row 41, built without it, did not (-1.0%, p=0.105).
Inferred: code layout. The targets are real (+18.4%, +11.5%, 10/10 each), in the brief's +10-30%.
Profile (`perf/pv-smssv2-1209-1825/`): hashtableDuplicate 15.2% inclusive, setTypeAddAux 66.8% to
54.1% (only the second set is still inserted), IPC 2.21 to 2.33; siphash only 8.3% to 7.9% because
the second set still hashes; rehashEntry 2.7% in cand (the copy inherits the source's rehash).

## Correctness

- `make` (nice -j8) clean, no warnings, all three code branches; clang-format 18.1.8 (`~/.local/bin/clang-format`).
- `./runtest --clients 4 --baseport 23200 --single unit/type/set`: 122 ok, 0 failed on row 41 v1, row 41 v2, row 40 v1, row 40 v2.
- `make -C src test-unit` (gtest from /usr/local via GTEST_CFLAGS/GTEST_LIBS): all 991 passed, incl. new
  `HashtableTest.duplicate` (empty, 1000 entries, one 30-entry bucket chain, a rehashing table).
- Differential `diff_sunion.py` (extended from perf-sunion-direct-largest: numeric members in every
  encoding so intset/listpack members collide with hashtable ones, encodings read with OBJECT ENCODING,
  SUNIONSTORE destination encoding compared across servers, one SUNIONSTORE into its own source per dataset),
  600 datasets, seed 1209:
  - #274 vs row 41 v1: 6,000 checks, 0 mismatches, 859 queries on the new mixed path.
  - #274 vs #274+#5225 vs row 40 v1 cand: 9,600 checks, 0 mismatches.
  - #274 vs row 41 v2: 6,600 checks, 0 mismatches, 856 mixed-path queries.
  - #274 vs #274+#5225 vs row 40 v2 cand: 9,600 checks, 0 mismatches; 1,448 SUNIONSTORE queries with a hashtable result and hashtable largest input.
- Desktop leak check (row 40 v1 cand): 1,500 x (SUNIONSTORE + DEL, two mixed SUNIONs), used_memory flat after the first 500.

## Commands

```
results/perf-sunion-mixed-store/run-sms.sh    pv-sms-1209-1710 10    # row 41 v1
results/perf-sunion-mixed-store/run-smss.sh   pv-smss-1209-1722 10   # row 40 v1
results/perf-sunion-mixed-store/run-smsv2.sh  pv-smsv2-1209-1819 10  # row 41 v2
results/perf-sunion-mixed-store/run-smssv2.sh pv-smssv2-1209-1825 10 # row 40 v2
kit/bin/verdict.py <run>/<bench>-r{1..10}.results.json --targets ...; kit/bin/paired.py (same files)
```
Specs and fill: `docs/specs/pv-dt-sms{,-prof}.yaml`, `pv-dt-smss{,-prof}.yaml`, `fill_sms.py` (copies here).
