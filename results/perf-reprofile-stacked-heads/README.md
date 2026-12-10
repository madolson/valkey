# reprofile-stacked-heads (HYPOTHESES.md row 82)

**Verdict: NEUTRAL (profile-only; no Valkey change, no A/B verdict, no PR).** Every open WIN PR
stacked on upstream e0f56bca2 and profiled against it. Three frames above ~5% of the main thread
have no covering row (H-A, H-B, H-C below); everything else maps to an existing row.

- Base: upstream/unstable `e0f56bca209b86899bb434ba7bdc18821fd050eb`.
- Cand: `perf-reprofile-stacked-heads` at `1a9464558a7400ad66ee747a0623513ee303db11` (merge commits
  only; this README commit comes after and is not what ran).
- Run: `pv-rsh-1210-1401` (one pair, ttl 2.5 h, actual $4.36), c7i.4xlarge server / c7i.8xlarge
  loadgen, us-west-2a, kernel 6.18.65-133.194.amzn2023, AMI ami-024353d98924e8cab.

## Integration branch

`git merge --no-ff` in this order onto e0f56bca2 (`git merge-base --is-ancestor` gave the stacks):

| order | PR | branch | contains |
|---|---|---|---|
| 1 | #281 | perf-string-alloc-known-size | #269 perf-val-prefetch-lines, #275 perf-embstr-value-prefetch |
| 2 | #279 | perf-hgetall-double-buffer | #271 perf-hgetall-entry-lines |
| 3 | #273 | perf-mainthread-batch-prefetch | (with the #45 use-after-free fix `830a78d8f`) |
| 4 | #270 | perf-sunion-borrow | |
| 5 | #274 | perf-sunion-direct-largest | |
| 6 | #276 | perf-sunion-mixed-store-v2 | #274 |
| 7 | #278 | perf-sunionstore-copy-clean | #274 |
| 8 | #286 | perf-zinter-no-alloc-on-prefetch | #283 perf-zsetop-btree-prefetch-v2, #280 perf-zset-bulk-load, #277 perf-zrange-fbtree-prefetch |
| 9 | #282 | perf-zunion-hash-insert | #280, #277 |
| 10 | #285 | perf-zset-bulk-load-other-paths | #280, #277 |

All 17 open `perf-*` needs-review PRs (#269-#286) are in except **#284 perf-zinter-lookup-no-alloc:
skipped**, conflicts in `src/t_zset.c` with #286, which supersedes it on the #283 stack (row 78).
No other merge conflicted. #273 acts with io-threads off (it batches main-thread reads), so it is
active in every profile here; the brief's note that it only acts with io-threads is wrong for
this PR (#273's own A/B ran at io-threads 1).

Build: `nice -n 10 make -j8`, no warnings. Smoke test (desktop, port 23400):
`./runtest --clients 4 --baseport 23400 --single unit/type/zset --single unit/type/set --single
unit/type/hash --single unit/type/list --single unit/type/string`: **1034 passed, 0 failed**
(`smoke-test.log`).

## How it ran

Specs (copies, workloads cut, fills unchanged): `rsh-dt.yaml` (pv-dt, all 7), `rsh-cc.yaml` /
`rsh-cc2.yaml` (pv-cc, mix-p1 and mix-p16), `rsh-zl.yaml` (pv-zl of
perf-zinter-no-alloc-on-prefetch, zinter2, zunion2, zrange100). Drivers `run.sh`, `run2.sh`.

1. `vph up` + `vph setup` (dt spec), base = e0f56bca2 (valkey-io), cand = 1a9464558 (madolson).
2. Profiles per HARNESS.md: one bench per spec per variant, `--set benchmark.duration_s=60`,
   `srvperf.sh` 30 s from 20 s into each workload (25 s for cachecannon, whose prefill runs inside
   the workload). Order base, cand per spec.
3. 3 alternating throughput rounds per spec (`ab.sh`, bench `tp<spec>-r1..3`).

Problems: `run.sh`'s setup used the dt spec, so the loadgen had no cachecannon and the first cc
profiles failed (`KeyError: 'cachecannon'`, `prof-cc-*.log`). `run.sh` was SIGKILLed after the zl
profiles (its `ctxdt-r1` round was cut during fill; abandoned, no results) and `run2.sh` reran
`vph setup` with the cc spec, the cc profiles (`prof-cc2-*`), then the throughput rounds. The
profile benches ran both variants before the first throughput round and stand in for the discarded
warm-up round. The ttl was 2.5 h, not the brief's 2 h: the plan estimated ~110 min of work.

Profile checks: each capture shows its own command (`*Command` frame share per capture; sunion's
base command is `sunionDiffGenericCommand.constprop.1`). Leaf instruction addresses came from the
raw `perf script` output in S3 and the cand binary copied off the server host (`leaf-evidence.txt`,
`leaf.py`). Tables: `frames.py` (self = leaf frame; inclusive = frames under `call()`, plus
top-level buckets in brackets; suffixes like `.constprop.N` merged). IPC per capture:
`perf/pv-rsh-1210-1401/*.stat.txt`.

## Throughput, context only (not a verdict: the stack is not a reviewable change)

3 v 3 rounds, run pv-rsh-1210-1401, verdict.py tables `tpdt.context.md`, `tpcc.context.md`,
`tpzl.context.md` (verdict.py says INCONCLUSIVE for every row: 3 < 5 trials).

| workload | tool | base ops/s | cand ops/s | delta | CoV base/cand | p99 ms base/cand |
|---|---|---|---|---|---|---|
| sinter | valkey-benchmark | 19,465 | 19,444 | -0.1% | 0.010/0.003 | 2.895/2.895 |
| sunion | valkey-benchmark | 2,797 | 9,281 | +231.8% | 0.006/0.004 | 18.159/5.431 |
| smembers | valkey-benchmark | 21,142 | 20,873 | -1.3% | 0.010/0.018 | 3.095/3.159 |
| lrange100 | valkey-benchmark | 126,784 | 124,664 | -1.7% | 0.008/0.018 | 0.695/0.703 |
| hgetall | valkey-benchmark | 19,285 | 24,138 | +25.2% | 0.109/0.015 | 3.215/2.607 |
| lpush | valkey-benchmark | 173,021 | 189,884 | +9.8% | 0.020/0.037 | 0.519/0.455 |
| hset | valkey-benchmark | 171,259 | 187,661 | +9.6% | 0.033/0.032 | 0.575/0.503 |
| mix-p1 | cachecannon | 205,722 | 237,363 | +15.4% | 0.003/0.016 | 0.761/0.622 |
| mix-p16 | cachecannon | 1,088,405 | 1,244,366 | +14.3% | 0.011/0.002 | 1.646/1.490 |
| zinter2 | valkey-benchmark | 15,243 | 19,634 | +28.8% | 0.009/0.004 | 3.599/2.863 |
| zunion2 | valkey-benchmark | 2,422 | 4,352 | +79.7% | 0.002/0.002 | 21.007/11.815 |
| zrange100 | valkey-benchmark | 69,928 | 100,508 | +43.7% | 0.007/0.017 | 1.103/0.863 |

hgetall base CoV 10.9% (one low base round). sinter, smembers and lrange100 are untouched by the
stack and sit at the layout floor.

## Frames above ~5% of the main thread (cand) and what covers them

| workload | frame (cand %) | covered by |
|---|---|---|
| sinter | `siphash` 18.2 self | rows 18 (DROPPED, hash choice is a TSC call), 24 (DROPPED) |
| sinter | `hashtableNext` 13.3 self, `prefetchBucketEntries` 4.8 | **H-A (new)** |
| sinter | `sdsType` 12.3 self (9.6 under `dictSdsKeyCompare`: element compare miss in sets[1]), `findKeyInBucketSSE2` 8.6, `findBucket` 5.1 | rows 2 (LOSS), 23 (LOSS): batched/prefetched lookup; IPC 2.63, OoO already overlaps |
| sunion | `hashtableNext` 18.8 self, `prefetchBucketEntries` 5.4 | **H-A** |
| sunion | `siphash` 9.5 | row 18 |
| sunion | `_addReplyPayloadToList` 7.4 | row 51 (upstream #4869) |
| smembers | `hashtableNext` 23.8 self, `prefetchBucketEntries` 6.3, `sinterGenericCommand` 5.0 | **H-A** |
| smembers | `_addReplyPayloadToList` 9.6 | row 51 (diffuse per-call cost, no hot instruction) |
| lrange100 | memmove 14.1 (element copy), kernel leaf 48% | rows 20, 19 (DROPPED) |
| hgetall | memmove 12.2, `_addReplyBulkCBufferFused` 7.9, `rep_movs_alternative` 6.6 (kernel copy) | rows 7/42 (WIN, in cand), 20, 19 |
| hgetall | `_addReplyPayloadToList` 8.0 | row 51 |
| hgetall | `hashtableNext` 6.3 | H-A (small reach here) |
| lpush | memmove 10.1 (listpack head shift), kernel leaf 66% | rows 22, 19 (DROPPED) |
| hset | kernel leaf 72.5%, `_raw_spin_lock` 6.9 | row 19; no Valkey frame above 3% |
| mix-p1 | kernel leaf 71%, `_raw_spin_lock` 7.1 | row 19; Valkey `call()` is 9.6% inclusive |
| mix-p16 | `hashtableIncrementalFindStep` 5.8 (key-lookup miss inside the batch prefetch) | rows 5, 23 |
| mix-p16 | `prefetchStringValue` 5.3 (3.2 on the 2nd `prefetcht0`) | row 25 (DROPPED, at floor) |
| mix-p16 | `__rdtsc` 5.3 (`getMonotonicUs` 6.3 incl.) | row 12 (upstream #4642, open) |
| zinter2 | `hashtableIncrementalFindStep` 22.6 | row 74 (LOSS) |
| zinter2 | `fbtreePrefetchAhead` 12.6 | **H-B (new)**; related rows 52 (LOSS), 62 (DROPPED) |
| zinter2 | `siphash` 10.0 | row 18 |
| zinter2 | `zuiNext` 8.8 | row 81 (RUNNING) |
| zinter2 | memmove 6.1 (`sdswrite` <- `zuiSdsFromValue`, first touch of the src item) | rows 72/78 |
| zunion2 | page faults 7.2 + `madvise` 2.0 (TLB shootdown `smp_call_function_many_cond` 5.8) | **H-C (new)**; row 71 (DROPPED) had the mechanism, not this reach |
| zunion2 | `fbtreePrefetchAhead` 7.8 | H-B |
| zunion2 | `orderedIndexSortItems` 6.2 + `msort_with_tmp` 2.4 | rows 63 (LOSS), 73 (DROPPED) |
| zunion2 | memmove 6.7 (sdswrite 1.9, reply 2.2, qsort 0.8), `siphash` 6.1 | rows 72/78, 18 |
| zunion2 | `hashtableFindPositionForInsert` 25.7 inclusive | row 64 (WIN #282, in cand) |
| zrange100 | memmove 26.1 (reply copy), kernel leaf 33% | rows 62, 20, 19 |
| zrange100 | `fbtreePrefetchAhead` 7.4 | H-B; row 52 (LOSS) |
| zrange100 | `genericZrangebyrankCommand` 6.9 self | row 61 (DROPPED) |

## New hypotheses

**H-A hashtable-iter-bucket-batch.** Reply-only walks of a hashtable set (SMEMBERS, the direct
SUNION reply, the SINTER sets[0] walk, HGETALL's collect phase) pay the generic iterator per
element: `setTypeNext` -> `hashtableNext` -> `hashtableNext.part.0`, with the iterator state
reloaded from memory each call and one position stepped and tested at a time
(`src/hashtable.c:2384`, `src/t_set.c:360`). Evidence: `hashtableNext` self 23.8% smembers, 18.8%
sunion, 13.3% sinter, 6.3% hgetall (cand); IPC 3.18 smembers / 3.27 sunion, so it is instruction
bound, not miss bound; samples spread over the entry and per-position code
(`hashtableNext.part.0+0x3f` 3.4%, `hashtableNext+0x4` 2.4%, `+0x21` 2.0%, the rest under 1.1% each,
`leaf-evidence.txt`); branch misses 1.4/kinst on smembers. Change: an API that returns every filled
entry of the current bucket at once (walk the presence mask with ctz), used by `setTypeNext`'s
hashtable path or directly by the reply loops. Expected (inferred): +8-15% smembers and sunion,
+3-5% sinter. Cost M. Check before the A/B: perf annotate `hashtableNext.part.0` on the stack to
confirm the per-position loop, not the bucket load, holds the samples.

**H-B fbtree-prefetch-two-stage.** `fbtreePrefetchAhead` (`src/fbtree.c:1545`) prefetches item
`values[pos+16]` but must demand-load that slot and, at a leaf boundary, the next leaf's header.
Those loads miss: on zinter2 (reverse walk in `zuiNext`) 3.7% of the main thread sits on the
`prefetcht0 (%rcx)` right after `mov 0x10(%rdx,%rcx,8),%rcx` (the slot load) and 3.1% after
`movzbl 0x1(%rdx)` (leaf `num_items`), `leaf-evidence.txt`. Self 12.6% zinter2, 7.8% zunion2,
7.4% zrange100. Change: prefetch the `values[]` line and the next leaf's header about two
distances ahead, so the pointer load at one distance hits. Row 52 cut the helper's own
instructions and the miss moved into the caller; this targets the miss itself. Expected
(inferred): +4-7% zinter2, +2-4% zunion2 and zrange100 (the latter two near the floor). Cost S.

**H-C hashtable-bucket-alloc-no-zero-purge.** On the stack, zunion2 spends 7.2% of the main thread
in page faults and 2.0% in `madvise`, with TLB-shootdown IPIs at 5.8% (base: 2.8% and 1.0%).
#282 presizes the per-command result table to the sum of the inputs (2 x 600 here), so its bucket
array is a jemalloc large extent (inferred: ~1200 entries need 256 buckets x 64 B = 16 KB, jemalloc's
smallest large class). `zcalloc` (`src/hashtable.c:799`) on a reused dirty extent makes
jemalloc zero it by purging (`je_extent_commit_zero` -> `ehooks_zero` -> `pages_purge_forced`,
MADV_DONTNEED); the first read then maps the zero page and the first write copies it
(`wp_page_copy` 5.4%, fault IP under `hashtableFindPositionForInsert`), each with a shootdown IPI.
Change: for bucket arrays in a size window (from the large-extent threshold, 16 KB, up to about
1 MB) allocate with `zmalloc` and `memset`, so a reused dirty extent is written in place. Row 71
dropped this for a 0.2-0.5% realistic reach and because memset costs on fresh extents; the window
keeps fresh huge tables on calloc, and the reach here is ZUNION/ZINTER/ZDIFF reply tables and any
temporary set/hash table in that size range. Expected (inferred): +5-8% zunion2, also
zunionstore2. Cost S. Check: count `madvise` calls per ZUNION with and without the change
(`perf stat -e syscalls:sys_enter_madvise`) before the A/B.

None for the rest: every other frame above ~5% maps to a row above or is kernel time (row 19).
Reply building (`_addReplyPayloadToList` 7-10% on large array replies) has no single hot
instruction and is upstream #4869's area.

## Per-workload frames (main thread, base vs cand)

Shares are of main-thread samples. Kernel frames are listed by name; `[kernel leaf]` sums them.
### sinter

Nothing moved: no stacked PR touches SINTER. #273 moves execution under `processClientsCommandsBatch`. Files: `perf/pv-rsh-1210-1401/prof-dt-{base,cand}-sinter.*`.

Self

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `siphash` | 17.5 | 18.2 | +0.7 |
| `hashtableNext` | 13.5 | 13.3 | -0.2 |
| `sdsType` | 13.2 | 12.3 | -0.9 |
| `findKeyInBucketSSE2` | 5.1 | 8.6 | +3.5 |
| `findBucket` | 7.9 | 5.1 | -2.9 |
| `prefetchBucketEntries` | 4.8 | 4.8 | +0.0 |
| `sdslen` | 3.9 | 4.2 | +0.3 |
| `setTypeNext` | 2.5 | 2.8 | +0.3 |
| `__memcmp_evex_movbe` | 2.7 | 2.3 | -0.4 |
| `setTypeIsMemberAux` | 1.9 | 2.1 | +0.2 |
| `sinterGenericCommand` | 1.9 | 1.9 | +0.1 |
| `hashtableFind` | 1.6 | 1.4 | -0.2 |
| `_mm_set_epi8` | 1.6 | 1.4 | -0.2 |
| `hashtableSize` | 1.6 | 1.5 | -0.1 |
| `hashKey` | 1.3 | 1.3 | +0.0 |

Inclusive (frames under call(); [x] = top-level buckets)

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `[readQueryFromClient]` | 94.5 | 84.9 | -9.6 |
| `[processClientsCommandsBatch]` | 0.0 | 92.9 | +92.9 |
| `[call]` | 91.6 | 92.4 | +0.7 |
| `sinterGenericCommand` | 91.4 | 92.2 | +0.8 |
| `setTypeIsMemberAux` | 56.3 | 56.8 | +0.5 |
| `hashtableFind` | 53.5 | 53.9 | +0.4 |
| `setTypeNext` | 30.6 | 31.2 | +0.5 |
| `findBucket` | 30.7 | 30.5 | -0.2 |
| `findKeyInBucketSSE2` | 21.1 | 23.6 | +2.5 |
| `hashtableNext` | 22.7 | 23.2 | +0.5 |
| `hashKey` | 20.5 | 21.2 | +0.8 |
| `siphash` | 17.5 | 18.1 | +0.7 |
| `sdslen` | 17.0 | 16.4 | -0.6 |
| `checkCandidateInBucket` | 14.0 | 13.2 | -0.8 |
| `compareKeys` | 13.5 | 12.6 | -0.9 |

### sunion

#270/#274/#276: the insert path (`setTypeAddAux` 72%, rehash 30%, `_sdsnewlen` 13%, lazyfree IPIs 3%) is gone; the largest input is replied directly, so iteration (`hashtableNext` 8.1% to 18.8%) and reply building (`_addReplyPayloadToList` 0.5% to 7.4%) now lead. Files: `perf/pv-rsh-1210-1401/prof-dt-{base,cand}-sunion.*`.

Self

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `hashtableNext` | 8.1 | 18.8 | +10.7 |
| `siphash` | 10.7 | 9.5 | -1.2 |
| `findBucketForInsert` | 9.9 | 0.0 | -9.9 |
| `_addReplyPayloadToList` | 0.5 | 7.4 | +6.8 |
| `prefetchBucketEntries` | 2.9 | 5.4 | +2.5 |
| `sdslen` | 3.0 | 4.8 | +1.8 |
| `_addReplyBulkCBufferFused` | 1.7 | 4.3 | +2.6 |
| `__memmove_avx512_unaligned_erms` | 2.0 | 3.7 | +1.7 |
| `sdsType` | 1.9 | 3.4 | +1.6 |
| `sunionDiffGenericCommand` | 0.2 | 3.3 | +3.1 |
| `smp_call_function_many_cond` | 3.0 | 0.0 | -3.0 |
| `findKeyInBucketSSE2` | 2.3 | 2.9 | +0.6 |
| `rehashEntry` | 2.7 | 0.0 | -2.7 |
| `_addReplyToBufferOrList` | 0.5 | 2.4 | +1.9 |
| `findBucket` | 2.1 | 2.2 | +0.1 |

Inclusive (frames under call(); [x] = top-level buckets)

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `[readQueryFromClient]` | 97.2 | 89.3 | -7.9 |
| `[call]` | 96.6 | 91.8 | -4.8 |
| `sunionDiffGenericCommand` | 96.6 | 91.7 | -4.9 |
| `[processClientsCommandsBatch]` | 0.0 | 92.1 | +92.1 |
| `setTypeAddAux` | 72.1 | 0.0 | -72.1 |
| `hashtableFindPositionForInsert` | 56.3 | 0.0 | -56.3 |
| `setTypeNext` | 17.0 | 37.4 | +20.4 |
| `findBucket` | 36.7 | 8.1 | -28.6 |
| `rehashStepOnReadIfNeeded` | 30.5 | 0.2 | -30.3 |
| `hashtableNext` | 13.9 | 28.8 | +14.9 |
| `rehashStepExpand` | 28.2 | 0.0 | -28.2 |
| `_addReplyBulkCBufferFused` | 6.0 | 24.6 | +18.6 |
| `hashtableFind` | 0.0 | 20.9 | +20.8 |
| `rehashEntry` | 17.3 | 0.0 | -17.3 |
| `findBucketForInsert` | 16.9 | 0.0 | -16.9 |

### smembers

Nothing moved (control): `hashtableNext` 22.8% to 23.8%. Files: `perf/pv-rsh-1210-1401/prof-dt-{base,cand}-smembers.*`.

Self

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `hashtableNext` | 22.8 | 23.8 | +1.1 |
| `_addReplyPayloadToList` | 9.8 | 9.6 | -0.1 |
| `prefetchBucketEntries` | 5.7 | 6.3 | +0.6 |
| `sinterGenericCommand` | 5.3 | 5.0 | -0.3 |
| `__memmove_avx512_unaligned_erms` | 5.1 | 4.4 | -0.7 |
| `_addReplyBulkCBufferFused` | 4.6 | 4.8 | +0.2 |
| `sdslen` | 4.6 | 4.8 | +0.2 |
| `sdsType` | 3.3 | 3.2 | -0.1 |
| `setTypeNext` | 3.3 | 2.9 | -0.4 |
| `isCopyAvoidPreferred` | 2.9 | 2.6 | -0.3 |
| `_addReplyToBufferOrList` | 2.8 | 2.7 | -0.1 |
| `prepareClientToWrite` | 2.6 | 2.0 | -0.5 |
| `addReplyBulkCBuffer` | 1.9 | 2.0 | +0.1 |
| `_addReplyToBuffer` | 1.7 | 1.5 | -0.2 |
| `validateElementIfNeeded` | 1.2 | 1.5 | +0.2 |

Inclusive (frames under call(); [x] = top-level buckets)

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `[readQueryFromClient]` | 89.8 | 52.0 | -37.8 |
| `[processClientsCommandsBatch]` | 0.0 | 87.7 | +87.7 |
| `[call]` | 87.3 | 87.2 | -0.1 |
| `sinterGenericCommand` | 87.0 | 87.0 | -0.1 |
| `setTypeNext` | 44.3 | 46.3 | +2.0 |
| `[beforeSleep]` | 0.4 | 38.3 | +37.9 |
| `hashtableNext` | 33.2 | 35.6 | +2.4 |
| `_addReplyBulkCBufferFused` | 30.0 | 28.9 | -1.0 |
| `_addReplyPayloadToList` | 15.3 | 15.1 | -0.2 |
| `[kernel leaf]` | 10.2 | 10.1 | -0.0 |
| `prefetchNextBucketEntries` | 8.5 | 9.3 | +0.8 |
| `sdslen` | 7.8 | 7.9 | +0.1 |
| `_addReplyToBufferOrList` | 7.5 | 6.8 | -0.7 |
| `addReplyBulkCBuffer` | 6.5 | 6.2 | -0.3 |
| `prefetchBucketEntries` | 5.8 | 6.4 | +0.6 |

### lrange100

#273: `objectEmbeddedData` (key-object miss) 2.3% to 0.1%; element copy (memmove 12.6% to 14.1%) and the kernel (48%) remain. Files: `perf/pv-rsh-1210-1401/prof-dt-{base,cand}-lrange100.*`.

Self

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `__memmove_avx512_unaligned_erms` | 12.6 | 14.1 | +1.4 |
| `_raw_spin_lock` | 4.9 | 4.5 | -0.4 |
| `rep_movs_alternative` | 3.9 | 3.6 | -0.3 |
| `lpSeek` | 3.3 | 3.1 | -0.1 |
| `ena_start_xmit` | 3.1 | 2.9 | -0.2 |
| `_addReplyBulkCBufferFused` | 2.5 | 2.7 | +0.1 |
| `quicklistNext` | 2.6 | 2.1 | -0.5 |
| `tcp_sendmsg_locked` | 2.4 | 2.6 | +0.2 |
| `lpNext` | 1.6 | 2.3 | +0.7 |
| `sock_poll` | 2.0 | 2.3 | +0.3 |
| `objectEmbeddedData` | 2.3 | 0.1 | -2.1 |
| `tcp_recvmsg_locked` | 2.1 | 1.7 | -0.4 |
| `_addReplyPayloadToBuffer` | 1.6 | 1.9 | +0.3 |
| `lpCurrentEncodedSizeUnsafe` | 1.8 | 1.9 | +0.1 |
| `tcp_poll` | 1.5 | 1.7 | +0.2 |

Inclusive (frames under call(); [x] = top-level buckets)

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `[readQueryFromClient]` | 60.7 | 44.3 | -16.5 |
| `[kernel leaf]` | 48.1 | 48.0 | -0.2 |
| `[beforeSleep]` | 31.7 | 47.5 | +15.8 |
| `[processClientsCommandsBatch]` | 0.0 | 45.8 | +45.8 |
| `[call]` | 42.4 | 42.4 | -0.0 |
| `addListQuicklistRangeReply` | 35.6 | 39.3 | +3.7 |
| `[writeToClient]` | 31.2 | 30.6 | -0.7 |
| `addWritePreparedReplyBulkCBuffer` | 21.2 | 23.1 | +1.9 |
| `_addReplyBulkCBufferFused` | 21.2 | 23.1 | +1.9 |
| `__memmove_avx512_unaligned_erms` | 12.6 | 14.1 | +1.5 |
| `quicklistNext` | 12.8 | 14.1 | +1.3 |
| `_addReplyToBufferOrList` | 11.9 | 11.5 | -0.4 |
| `[connSocketRead]` | 11.7 | 10.7 | -1.0 |
| `_addReplyToBuffer` | 9.8 | 9.6 | -0.2 |
| `_addReplyPayloadToBuffer` | 9.8 | 9.6 | -0.2 |

### hgetall

#271/#279: memmove 29.7% to 12.2%, `sdsGetAuxBit` 6.7% to 1.1%; `hashTypeCollectPrefetchBatch` 15.5% inclusive is the new prefetch phase. Files: `perf/pv-rsh-1210-1401/prof-dt-{base,cand}-hgetall.*`.

Self

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `__memmove_avx512_unaligned_erms` | 29.7 | 12.2 | -17.5 |
| `_addReplyPayloadToList` | 4.7 | 8.0 | +3.3 |
| `_addReplyBulkCBufferFused` | 5.9 | 7.9 | +2.1 |
| `sdsGetAuxBit` | 6.7 | 1.1 | -5.5 |
| `rep_movs_alternative` | 5.5 | 6.6 | +1.1 |
| `hashtableNext` | 5.3 | 6.3 | +1.0 |
| `sdslen` | 2.7 | 4.9 | +2.2 |
| `prefetchBucketEntries` | 2.3 | 3.9 | +1.6 |
| `_addReplyToBufferOrList` | 1.9 | 2.7 | +0.8 |
| `hashTypeCollectPrefetchBatch` | 0.0 | 2.7 | +2.7 |
| `hashTypeReplyNonVolatileHashtable` | 2.2 | 2.5 | +0.3 |
| `string2ll` | 2.3 | 2.2 | -0.1 |
| `ena_start_xmit` | 1.8 | 2.1 | +0.4 |
| `__iowrite64_copy` | 1.8 | 2.1 | +0.3 |
| `_addReplyPayloadToBuffer` | 1.3 | 2.0 | +0.6 |

Inclusive (frames under call(); [x] = top-level buckets)

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `[readQueryFromClient]` | 78.8 | 37.3 | -41.5 |
| `[call]` | 75.6 | 69.5 | -6.1 |
| `genericHgetallCommand` | 75.2 | 69.0 | -6.2 |
| `hashTypeReplyNonVolatileHashtable` | 73.7 | 68.0 | -5.7 |
| `[processClientsCommandsBatch]` | 0.0 | 70.3 | +70.3 |
| `_addReplyBulkCBufferFused` | 50.6 | 40.6 | -10.0 |
| `addWritePreparedReplyBulkCBuffer` | 50.6 | 40.5 | -10.1 |
| `[beforeSleep]` | 0.8 | 37.3 | +36.4 |
| `__memmove_avx512_unaligned_erms` | 30.2 | 12.4 | -17.8 |
| `[kernel leaf]` | 21.8 | 26.6 | +4.8 |
| `_addReplyPayloadToList` | 12.2 | 17.7 | +5.5 |
| `hashTypeCollectPrefetchBatch` | 0.0 | 15.5 | +15.5 |
| `hashtableNext` | 9.6 | 12.8 | +3.2 |
| `_addReplyToBufferOrList` | 8.3 | 10.8 | +2.5 |
| `entryGetValue` | 10.5 | 7.8 | -2.7 |

### lpush

#273: `lookupKey` 5.2% to 1.1%; kernel 64-66% and the listpack head shift (memmove 10%) remain. Files: `perf/pv-rsh-1210-1401/prof-dt-{base,cand}-lpush.*`.

Self

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `__memmove_avx512_unaligned_erms` | 9.7 | 10.1 | +0.5 |
| `_raw_spin_lock` | 6.3 | 6.9 | +0.5 |
| `ena_start_xmit` | 4.4 | 4.6 | +0.3 |
| `sock_poll` | 4.4 | 4.1 | -0.3 |
| `tcp_recvmsg_locked` | 3.5 | 3.3 | -0.2 |
| `rep_movs_alternative` | 3.2 | 3.2 | +0.1 |
| `lpFirst` | 2.9 | 2.9 | +0.1 |
| `objectEmbeddedData` | 2.8 | 0.2 | -2.6 |
| `tcp_poll` | 2.7 | 2.6 | -0.1 |
| `quicklistPush` | 1.8 | 2.2 | +0.4 |
| `tcp_current_mss` | 1.6 | 1.3 | -0.4 |
| `avc_lookup` | 1.5 | 1.1 | -0.4 |
| `__alloc_skb` | 1.5 | 1.2 | -0.3 |
| `findKeyInBucketSSE2` | 1.4 | 0.2 | -1.2 |
| `entry_SYSCALL_64` | 1.3 | 1.3 | -0.0 |

Inclusive (frames under call(); [x] = top-level buckets)

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `[kernel leaf]` | 64.2 | 65.7 | +1.5 |
| `[readQueryFromClient]` | 52.1 | 41.4 | -10.7 |
| `[beforeSleep]` | 35.2 | 45.6 | +10.4 |
| `[writeToClient]` | 34.7 | 36.3 | +1.6 |
| `[processClientsCommandsBatch]` | 0.0 | 26.1 | +26.1 |
| `[call]` | 24.4 | 21.6 | -2.8 |
| `pushGenericCommand` | 22.0 | 19.3 | -2.8 |
| `[connSocketRead]` | 19.0 | 18.4 | -0.6 |
| `quicklistPushHead` | 14.0 | 14.7 | +0.7 |
| `lpPrepend` | 13.8 | 14.4 | +0.7 |
| `lpInsertImpl` | 10.9 | 11.4 | +0.6 |
| `lpInsert` | 10.9 | 11.4 | +0.6 |
| `[epoll_wait]` | 11.2 | 11.2 | +0.1 |
| `__memmove_avx512_unaligned_erms` | 10.0 | 10.6 | +0.6 |
| `lookupKeyWrite` | 5.2 | 1.2 | -4.0 |

### hset

#273: `findKeyInBucketSSE2` 6.5% to 0.3%, `hsetCommand` 16.5% to 5.7% inclusive; the kernel is 72.5% of the main thread. Files: `perf/pv-rsh-1210-1401/prof-dt-{base,cand}-hset.*`.

Self

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `_raw_spin_lock` | 6.3 | 6.9 | +0.6 |
| `findKeyInBucketSSE2` | 6.5 | 0.3 | -6.2 |
| `ena_start_xmit` | 4.7 | 4.4 | -0.4 |
| `sock_poll` | 4.6 | 4.5 | -0.1 |
| `tcp_recvmsg_locked` | 3.4 | 4.3 | +0.9 |
| `rep_movs_alternative` | 3.3 | 4.0 | +0.7 |
| `tcp_poll` | 2.8 | 3.5 | +0.8 |
| `vsetIsValid` | 3.5 | 0.7 | -2.8 |
| `hashtableIncrementalFindStep` | 0.0 | 2.4 | +2.4 |
| `__alloc_skb` | 1.5 | 1.6 | +0.2 |
| `avc_lookup` | 1.6 | 1.5 | -0.1 |
| `entry_SYSCALL_64` | 1.5 | 1.4 | -0.1 |
| `tcp_current_mss` | 1.5 | 1.5 | +0.0 |
| `skb_clone` | 1.3 | 1.5 | +0.1 |
| `ep_item_poll` | 1.4 | 1.3 | -0.1 |

Inclusive (frames under call(); [x] = top-level buckets)

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `[kernel leaf]` | 67.7 | 72.5 | +4.8 |
| `[readQueryFromClient]` | 48.2 | 39.2 | -9.0 |
| `[beforeSleep]` | 37.9 | 46.1 | +8.2 |
| `[writeToClient]` | 37.5 | 39.2 | +1.7 |
| `[connSocketRead]` | 19.0 | 21.6 | +2.6 |
| `[call]` | 19.8 | 8.8 | -10.9 |
| `[processClientsCommandsBatch]` | 0.0 | 17.5 | +17.5 |
| `hsetCommand` | 16.5 | 5.7 | -10.8 |
| `[epoll_wait]` | 12.2 | 12.7 | +0.5 |
| `findBucket` | 9.5 | 0.9 | -8.6 |
| `hashTypeSet` | 9.1 | 2.9 | -6.2 |
| `findKeyInBucketSSE2` | 8.6 | 0.7 | -7.9 |
| `hashtableFindPositionForInsert` | 7.3 | 0.9 | -6.4 |
| `[prefetchCommands]` | 0.0 | 6.1 | +6.1 |
| `hashTypeHasVolatileFields` | 3.5 | 0.8 | -2.8 |

### mix-p1

#273: `lookupKey` 12.3% to 2.9%, `objectEmbeddedData` 5.5% to 1.0%; kernel leaf 71%. Files: `perf/pv-rsh-1210-1401/prof-cc2-{base,cand}-mix-p1.*`.

Self

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `_raw_spin_lock` | 6.9 | 7.1 | +0.1 |
| `objectEmbeddedData` | 5.5 | 1.0 | -4.5 |
| `findKeyInBucketSSE2` | 4.7 | 0.2 | -4.5 |
| `ena_start_xmit` | 3.7 | 4.3 | +0.5 |
| `rep_movs_alternative` | 2.7 | 3.4 | +0.7 |
| `tcp_poll` | 2.0 | 3.2 | +1.2 |
| `sock_poll` | 2.6 | 3.2 | +0.6 |
| `tcp_recvmsg_locked` | 2.7 | 3.1 | +0.4 |
| `sdsType` | 3.1 | 0.2 | -2.9 |
| `_mm256_maskz_sub_epi8` | 1.9 | 2.3 | +0.3 |
| `__memmove_avx512_unaligned_erms` | 1.9 | 0.2 | -1.7 |
| `hashtableIncrementalFindStep` | 0.0 | 1.9 | +1.9 |
| `tcp_current_mss` | 1.4 | 1.7 | +0.3 |
| `avc_lookup` | 1.6 | 1.6 | -0.1 |
| `entry_SYSCALL_64` | 1.3 | 1.6 | +0.3 |

Inclusive (frames under call(); [x] = top-level buckets)

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `[kernel leaf]` | 62.3 | 71.3 | +8.9 |
| `[readQueryFromClient]` | 52.2 | 43.8 | -8.4 |
| `[beforeSleep]` | 37.5 | 42.7 | +5.3 |
| `[writeToClient]` | 37.0 | 40.1 | +3.1 |
| `[call]` | 23.9 | 9.6 | -14.3 |
| `[connSocketRead]` | 17.5 | 20.8 | +3.3 |
| `[processClientsCommandsBatch]` | 0.0 | 16.9 | +16.9 |
| `findBucket` | 13.6 | 4.1 | -9.5 |
| `lookupKey` | 12.3 | 2.9 | -9.4 |
| `[lookupKey]` | 12.3 | 2.9 | -9.4 |
| `dbFindWithDictIndex` | 12.2 | 2.7 | -9.5 |
| `kvstoreHashtableFind` | 12.2 | 2.7 | -9.5 |
| `hashtableFind` | 12.2 | 2.7 | -9.5 |
| `[epoll_wait]` | 8.7 | 11.6 | +2.9 |
| `findKeyInBucketSSE2` | 9.9 | 0.6 | -9.3 |

### mix-p16

#269/#281: value memmove 15.5% to 1.0%, `sz_index2size` 3.6% to 0.2%; `prefetchStringValue` 5.3% is new (the prefetch itself). Files: `perf/pv-rsh-1210-1401/prof-cc2-{base,cand}-mix-p16.*`.

Self

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `__memmove_avx512_unaligned_erms` | 15.5 | 1.0 | -14.5 |
| `hashtableIncrementalFindStep` | 5.2 | 5.8 | +0.5 |
| `prefetchStringValue` | 0.0 | 5.3 | +5.3 |
| `__rdtsc` | 4.4 | 5.3 | +0.9 |
| `__memcmp_evex_movbe` | 3.2 | 3.6 | +0.4 |
| `sz_index2size_lookup_impl` | 3.6 | 0.2 | -3.3 |
| `prefetchCommandQueueKeys` | 2.8 | 0.6 | -2.2 |
| `parseMultibulk` | 1.9 | 2.6 | +0.7 |
| `call` | 1.7 | 2.5 | +0.8 |
| `_raw_spin_lock` | 2.5 | 2.4 | -0.0 |
| `sdslen` | 1.3 | 1.8 | +0.5 |
| `ena_start_xmit` | 1.5 | 1.8 | +0.3 |
| `objectGetKey` | 1.6 | 1.8 | +0.2 |
| `processCommand` | 1.3 | 1.7 | +0.4 |
| `siphash` | 1.5 | 1.5 | -0.0 |

Inclusive (frames under call(); [x] = top-level buckets)

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `[readQueryFromClient]` | 83.7 | 80.9 | -2.8 |
| `[call]` | 35.7 | 25.1 | -10.6 |
| `[kernel leaf]` | 19.8 | 24.0 | +4.2 |
| `_addReplyBulkCBufferFused` | 16.2 | 1.8 | -14.5 |
| `__memmove_avx512_unaligned_erms` | 15.4 | 0.9 | -14.6 |
| `[beforeSleep]` | 13.1 | 15.0 | +1.9 |
| `[writeToClient]` | 13.0 | 14.8 | +1.8 |
| `[connSocketRead]` | 5.5 | 6.5 | +1.1 |
| `getMonotonicUs_x86` | 5.3 | 6.3 | +1.0 |
| `lookupKey` | 4.4 | 5.5 | +1.0 |
| `[lookupKey]` | 4.4 | 5.5 | +1.0 |
| `__rdtsc` | 4.4 | 5.3 | +0.9 |
| `getCommand` | 3.9 | 4.8 | +0.9 |
| `getGenericCommand` | 3.9 | 4.8 | +0.9 |
| `lookupKeyReadOrReply` | 3.8 | 4.7 | +0.9 |

### zinter2

#283/#286: `sdsType` 21.3% and `findKeyInBucketSSE2` 17.2% (per-probe misses) to ~0; the miss moved into `hashtableIncrementalFindStep` 22.6% and `fbtreePrefetchAhead` 12.6%. Files: `perf/pv-rsh-1210-1401/prof-zl-{base,cand}-zinter2.*`.

Self

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `hashtableIncrementalFindStep` | 0.3 | 22.6 | +22.4 |
| `sdsType` | 21.3 | 0.5 | -20.8 |
| `findKeyInBucketSSE2` | 17.2 | 0.0 | -17.1 |
| `fbtreePrefetchAhead` | 0.0 | 12.6 | +12.6 |
| `siphash` | 11.3 | 10.0 | -1.3 |
| `zuiNext` | 3.5 | 8.8 | +5.2 |
| `__memmove_avx512_unaligned_erms` | 3.5 | 6.1 | +2.6 |
| `hashtableFindBatch` | 0.0 | 4.4 | +4.4 |
| `zunionInterDiffGenericCommand` | 1.4 | 4.0 | +2.6 |
| `unpackScore` | 1.7 | 3.4 | +1.7 |
| `sdswrite` | 1.6 | 3.3 | +1.7 |
| `zsetExtractElement` | 2.9 | 0.5 | -2.3 |
| `fbtreePrev` | 2.5 | 0.6 | -2.0 |
| `findBucket` | 2.2 | 0.0 | -2.2 |
| `isPositionFilled` | 0.0 | 1.8 | +1.8 |

Inclusive (frames under call(); [x] = top-level buckets)

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `[readQueryFromClient]` | 96.4 | 84.8 | -11.6 |
| `[call]` | 93.8 | 92.3 | -1.5 |
| `zunionInterDiffGenericCommand` | 93.5 | 92.1 | -1.5 |
| `[processClientsCommandsBatch]` | 0.0 | 93.1 | +93.1 |
| `zuiFindBatch` | 0.0 | 57.8 | +57.8 |
| `zuiFind` | 55.6 | 0.0 | -55.6 |
| `hashtableFindBatch` | 0.0 | 44.3 | +44.3 |
| `hashtableFind` | 37.6 | 0.1 | -37.5 |
| `zuiNext` | 35.1 | 28.2 | -6.9 |
| `hashtableIncrementalFindStep` | 0.0 | 27.7 | +27.7 |
| `findBucket` | 24.8 | 0.1 | -24.7 |
| `orderedIndexItemGetElement` | 22.3 | 2.1 | -20.2 |
| `sdslen` | 21.9 | 1.8 | -20.0 |
| `findKeyInBucketSSE2` | 21.7 | 0.1 | -21.6 |
| `sdsType` | 21.3 | 0.5 | -20.9 |

### zunion2

#280/#282: `orderedIndexInsertItem` 35% to 0 (bulk load; `orderedIndexSortItems` 6.2% now); page faults 2.8% to 7.2% (presized table, see H-C). Files: `perf/pv-rsh-1210-1401/prof-zl-{base,cand}-zunion2.*`.

Self

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `sdsType` | 12.5 | 0.6 | -12.0 |
| `fbtreePrefetchAhead` | 0.0 | 7.8 | +7.8 |
| `__memcmp_evex_movbe` | 7.0 | 1.2 | -5.8 |
| `__memmove_avx512_unaligned_erms` | 4.0 | 6.7 | +2.7 |
| `orderedIndexSortItems` | 0.0 | 6.2 | +6.2 |
| `sdslen` | 6.2 | 3.3 | -2.9 |
| `siphash` | 5.5 | 6.1 | +0.6 |
| `leafNodeBinarySearch` | 5.7 | 0.0 | -5.7 |
| `smp_call_function_many_cond` | 1.5 | 4.6 | +3.1 |
| `zuiNext` | 1.4 | 3.9 | +2.5 |
| `findBucketForInsert` | 3.1 | 3.8 | +0.8 |
| `zunionInterDiffGenericCommand` | 0.9 | 3.2 | +2.3 |
| `hashtableNext` | 2.5 | 2.8 | +0.3 |
| `subtreeInsert` | 2.7 | 0.0 | -2.7 |
| `featureSearchSIMD_avx2` | 2.6 | 0.0 | -2.6 |

Inclusive (frames under call(); [x] = top-level buckets)

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `[readQueryFromClient]` | 97.0 | 78.3 | -18.7 |
| `[call]` | 96.3 | 80.6 | -15.7 |
| `zunionInterDiffGenericCommand` | 96.3 | 80.5 | -15.8 |
| `[processClientsCommandsBatch]` | 0.0 | 80.9 | +80.9 |
| `orderedIndexInsertItem` | 35.3 | 0.0 | -35.3 |
| `fbtreeInsert` | 35.2 | 0.0 | -35.2 |
| `subtreeInsert` | 30.6 | 0.0 | -30.6 |
| `hashtableFindPositionForInsert` | 21.4 | 25.7 | +4.3 |
| `leafNodeInsert` | 21.9 | 0.0 | -21.9 |
| `leafNodeBinarySearch` | 19.8 | 0.0 | -19.8 |
| `sdslen` | 18.7 | 3.2 | -15.5 |
| `sdscmp` | 17.5 | 0.0 | -17.5 |
| `[kernel leaf]` | 6.8 | 13.6 | +6.8 |
| `zuiNext` | 11.5 | 13.2 | +1.6 |
| `sdsType` | 12.5 | 0.4 | -12.1 |

### zrange100

#277: `genericZrangebyrankCommand` self 45.9% to 6.9% (item miss); memmove (reply copy) 8.6% to 26.1%, `fbtreePrefetchAhead` 7.4%. Files: `perf/pv-rsh-1210-1401/prof-zl-{base,cand}-zrange100.*`.

Self

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `genericZrangebyrankCommand` | 45.9 | 6.9 | -39.1 |
| `__memmove_avx512_unaligned_erms` | 8.6 | 26.1 | +17.5 |
| `fbtreePrefetchAhead` | 0.0 | 7.4 | +7.4 |
| `_raw_spin_lock` | 2.5 | 3.6 | +1.0 |
| `getSubtreeSize` | 2.2 | 2.8 | +0.7 |
| `_addReplyBulkCBufferFused` | 1.8 | 2.7 | +0.9 |
| `fbtreeNext` | 2.5 | 0.6 | -1.9 |
| `ena_start_xmit` | 1.6 | 2.3 | +0.7 |
| `fbtreeLength` | 1.5 | 2.0 | +0.5 |
| `rep_movs_alternative` | 1.4 | 2.0 | +0.7 |
| `tcp_sendmsg_locked` | 1.2 | 1.7 | +0.5 |
| `zrangeResultEmitCBufferToClient` | 1.1 | 1.6 | +0.5 |
| `sock_poll` | 0.6 | 1.3 | +0.7 |
| `sdslen` | 1.3 | 0.7 | -0.6 |
| `tcp_recvmsg_locked` | 0.8 | 1.3 | +0.5 |

Inclusive (frames under call(); [x] = top-level buckets)

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `[readQueryFromClient]` | 81.3 | 49.3 | -32.0 |
| `[call]` | 72.6 | 59.7 | -12.8 |
| `zrangeCommand` | 71.7 | 58.4 | -13.3 |
| `zrangeGenericCommand` | 71.7 | 58.4 | -13.3 |
| `genericZrangebyrankCommand` | 69.2 | 57.3 | -11.9 |
| `[processClientsCommandsBatch]` | 0.0 | 62.2 | +62.2 |
| `[beforeSleep]` | 15.2 | 45.3 | +30.0 |
| `zrangeResultEmitCBufferToClient` | 15.3 | 35.5 | +20.2 |
| `[kernel leaf]` | 22.8 | 32.9 | +10.0 |
| `_addReplyBulkCBufferFused` | 13.1 | 32.3 | +19.2 |
| `__memmove_avx512_unaligned_erms` | 8.6 | 26.1 | +17.5 |
| `[writeToClient]` | 15.0 | 21.3 | +6.3 |
| `[connSocketRead]` | 5.3 | 8.0 | +2.7 |
| `orderedIndexPrefetchAhead` | 0.0 | 7.6 | +7.6 |
| `fbtreePrefetchAhead` | 0.0 | 7.4 | +7.4 |
