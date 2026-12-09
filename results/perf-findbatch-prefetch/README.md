# findbatch-prefetch: LOSS

Replacing the body of `hashtableFindBatch` (round-robin `hashtableIncrementalFindStep`) with
"hash every key, prefetch its bucket, then a plain bucket walk per key" makes HMGET and ZMSCORE
slower: v2 -7.5% hmget128, -5.2% hmget16 at pipeline 16, -3.2% zmscore128, -3.6% zmscore16 at
pipeline 16 (all p=0.008, run `pv-fbv3-1209-0928`). Also prefetching each key's first matching
entry (v3) does not recover it (v3 vs v2 NEUTRAL everywhere). At 8 or 16 fields and pipeline 1
v2 is NEUTRAL on every target: those commands run near the network-bound ceiling (145-180k ops/s).
The +16% v2 gave over v1 on SINTER (`pv-setop-1209-0610`) does not carry over to the existing callers.

Base: upstream/unstable `c436cab4af62d73be3b8ff4ddf8e13ca08a65788`.
- v2 `57c847fb66a8acb8ec65f97cb2b593308c5c77be`: the brief's v2 body, but with one
  `rehashStepOnReadIfNeeded` per batch as on base (`1c295548c` did one per key via `findBucket`).
  `findBucket`'s walk is split into `static inline findBucketInTables`. Adds unit test
  `HashtableTest.find_batch` (present and absent keys while the table grows and shrinks).
- v3 `cae67ca3fb27516b54bf350b351956fa446bb75e` (code at branch head): v2 plus a pass that
  prefetches the first entry whose hash bits match in each key's first bucket.

## Why it loses (profile)

perf -F 499, 30 s inside a 60 s run, run `pv-fbpf-1209-0741` bench `prof`. Files (not on the
branch): `~/perf-valkey/results/perf-findbatch-prefetch/perf/pv-fbpf-1209-0741/prof-{base,cand}-*`.
Self time, main thread:

| | base hmget128 | v2 hmget128 | base smismember128 | v2 smismember128 |
|---|---|---|---|---|
| hashtableIncrementalFindStep + hashtableFindBatch + GetResult | 18.8% | 1.7% | 23.1% | 2.4% |
| findKeyInBucketSSE2 + findBucketInTables | - | 6.1% | - | 7.9% |
| sdsType (first read of the entry for the key compare) | 1.9% | 18.0% | 2.0% | 15.3% |

The state machine prefetches every key's candidate entry before it compares any of them, so entry
misses overlap. v2 overlaps only the bucket misses; each key's entry miss then stalls in
`sdsType`. v3 prefetches entries, but its pass reads each bucket right after the bucket prefetch
pass, so entry prefetches run at most one bucket miss ahead (inferred, v3 not profiled).

## A/B (EC2, valkey-benchmark, 5 alternating rounds per bench, c7i.4xlarge server / c7i.8xlarge loadgen, no host drift)

Fill `fill_fb.py` (replaces fill_dt: its set members are not 12-digit padded, so `__rand_int__`
cannot hit them): 3000 sets, 3000 hashes (64 B values), 3000 zsets (btree encoding), each with 1500
of 3000 possible members, so `-r 3000` gives ~50% hits. 8 client threads, 50 conns. Control lpush.
Specs `pv-fb.yaml`, `pv-fb2.yaml`, `pv-fb3.yaml`; results.json per round in the run-id directories.

### fb: v2 vs base, 8 and 16 members, pipeline 1 (run pv-fbpf-1209-0741)
| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| hmget16* | HMGET H:__rand_int__ f:__rand_int__ f:__ | 5/5 | 143,130 | 142,935 | -0.14% | 0.841 | 0.017/0.038 | 0.679/0.679 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.841 >= 0.01 |
| hmget8* | HMGET H:__rand_int__ f:__rand_int__ f:__ | 5/5 | 166,342 | 165,406 | -0.56% | 0.841 | 0.022/0.019 | 0.551/0.559 | +1.5% | NEUTRAL | |tput| < 2.0% or p=0.841 >= 0.01 |
| lpush | LPUSH l:__rand_int__ __data__ | 5/5 | 199,504 | 191,097 | -4.21% | 0.548 | 0.046/0.049 | 0.439/0.455 | +3.6% | NEUTRAL | |tput| < 2.0% or p=0.548 >= 0.01 |
| smismember16* | SMISMEMBER S:__rand_int__ m:__rand_int__ | 5/5 | 151,042 | 150,771 | -0.18% | 1.000 | 0.014/0.011 | 0.639/0.623 | -2.5% | NEUTRAL | |tput| < 2.0% or p=1.000 >= 0.01 |
| smismember8* | SMISMEMBER S:__rand_int__ m:__rand_int__ | 5/5 | 175,166 | 172,177 | -1.71% | 0.690 | 0.028/0.013 | 0.519/0.527 | +1.5% | NEUTRAL | |tput| < 2.0% or p=0.690 >= 0.01 |
| zmscore16* | ZMSCORE Z:__rand_int__ m:__rand_int__ m: | 5/5 | 144,311 | 145,191 | +0.61% | 1.000 | 0.025/0.018 | 0.679/0.671 | -1.2% | NEUTRAL | |tput| < 2.0% or p=1.000 >= 0.01 |
| zmscore8* | ZMSCORE Z:__rand_int__ m:__rand_int__ m: | 5/5 | 171,467 | 170,076 | -0.81% | 0.841 | 0.038/0.009 | 0.519/0.543 | +4.6% | NEUTRAL | |tput| < 2.0% or p=0.841 >= 0.01 |

### fb2: v2 vs base, 128 members at pipeline 1 and 16 at pipeline 16 (same hosts)
| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| hmget128* | HMGET H:__rand_int__ f:__rand_int__ f:__ | 5/5 | 48,072 | 45,078 | -6.23% | 0.008 | 0.009/0.008 | 1.519/1.575 | +3.7% | LOSS | tput -6.2% <= -5.0% |
| hmget16-p16* | HMGET H:__rand_int__ f:__rand_int__ f:__ | 5/5 | 310,773 | 301,564 | -2.96% | 0.008 | 0.006/0.011 | 2.903/2.975 | +2.5% | LOSS | tput -3.0%, p=0.008 |
| lpush | LPUSH l:__rand_int__ __data__ | 5/5 | 197,931 | 199,905 | +1.00% | 0.841 | 0.028/0.039 | 0.439/0.431 | -1.8% | NEUTRAL | |tput| < 2.0% or p=0.841 >= 0.01 |
| smismember128* | SMISMEMBER S:__rand_int__ m:__rand_int__ | 5/5 | 54,622 | 56,299 | +3.07% | 0.008 | 0.011/0.008 | 1.383/1.343 | -2.9% | WIN | tput +3.1%, p=0.008 |
| smismember16-p16* | SMISMEMBER S:__rand_int__ m:__rand_int__ | 5/5 | 371,389 | 370,622 | -0.21% | 0.690 | 0.009/0.012 | 2.463/2.455 | -0.3% | NEUTRAL | |tput| < 2.0% or p=0.690 >= 0.01 |
| zmscore128* | ZMSCORE Z:__rand_int__ m:__rand_int__ m: | 5/5 | 49,937 | 49,867 | -0.14% | 0.548 | 0.007/0.011 | 1.479/1.479 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.548 >= 0.01 |
| zmscore16-p16* | ZMSCORE Z:__rand_int__ m:__rand_int__ m: | 5/5 | 336,824 | 332,878 | -1.17% | 0.008 | 0.005/0.011 | 2.663/2.703 | +1.5% | NEUTRAL | |tput| < 2.0% or p=0.008 >= 0.01 |

### fb3: new hosts (run pv-fbv3-1209-0928), variants base / v2 (cand) / v3 (cand2). v2 vs base
| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| hmget128* | HMGET H:__rand_int__ f:__rand_int__ f:__ | 5/5 | 52,357 | 48,439 | -7.48% | 0.008 | 0.010/0.014 | 1.375/1.447 | +5.2% | LOSS | tput -7.5% <= -5.0% |
| hmget16-p16* | HMGET H:__rand_int__ f:__rand_int__ f:__ | 5/5 | 340,620 | 322,756 | -5.24% | 0.008 | 0.006/0.008 | 2.639/2.767 | +4.9% | LOSS | tput -5.2% <= -5.0% |
| hmget8* | HMGET H:__rand_int__ f:__rand_int__ f:__ | 5/5 | 182,542 | 180,747 | -0.98% | 0.032 | 0.008/0.023 | 0.479/0.487 | +1.7% | NEUTRAL | |tput| < 2.0% or p=0.032 >= 0.01 |
| lpush | LPUSH l:__rand_int__ __data__ | 5/5 | 213,695 | 210,404 | -1.54% | 0.421 | 0.029/0.027 | 0.399/0.383 | -4.0% | NEUTRAL | |tput| < 2.0% or p=0.421 >= 0.01 |
| smismember128* | SMISMEMBER S:__rand_int__ m:__rand_int__ | 5/5 | 60,904 | 61,607 | +1.15% | 0.222 | 0.008/0.022 | 1.215/1.207 | -0.7% | NEUTRAL | |tput| < 2.0% or p=0.222 >= 0.01 |
| zmscore128* | ZMSCORE Z:__rand_int__ m:__rand_int__ m: | 5/5 | 55,616 | 53,862 | -3.15% | 0.008 | 0.006/0.009 | 1.303/1.343 | +3.1% | LOSS | tput -3.2%, p=0.008 |
| zmscore16-p16* | ZMSCORE Z:__rand_int__ m:__rand_int__ m: | 5/5 | 374,376 | 360,912 | -3.60% | 0.008 | 0.001/0.010 | 2.415/2.487 | +3.0% | LOSS | tput -3.6%, p=0.008 |

### fb3: v3 vs base
| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| hmget128* | HMGET H:__rand_int__ f:__rand_int__ f:__ | 5/5 | 52,357 | 48,898 | -6.61% | 0.008 | 0.010/0.004 | 1.375/1.447 | +5.2% | LOSS | tput -6.6% <= -5.0% |
| hmget16-p16* | HMGET H:__rand_int__ f:__rand_int__ f:__ | 5/5 | 340,620 | 317,932 | -6.66% | 0.008 | 0.006/0.014 | 2.639/2.815 | +6.7% | LOSS | tput -6.7% <= -5.0% |
| hmget8* | HMGET H:__rand_int__ f:__rand_int__ f:__ | 5/5 | 182,542 | 175,313 | -3.96% | 0.008 | 0.008/0.018 | 0.479/0.479 | +0.0% | LOSS | tput -4.0%, p=0.008 |
| lpush | LPUSH l:__rand_int__ __data__ | 5/5 | 213,695 | 209,747 | -1.85% | 0.841 | 0.029/0.032 | 0.399/0.383 | -4.0% | NEUTRAL | |tput| < 2.0% or p=0.841 >= 0.01 |
| smismember128* | SMISMEMBER S:__rand_int__ m:__rand_int__ | 5/5 | 60,904 | 60,994 | +0.15% | 1.000 | 0.008/0.010 | 1.215/1.215 | +0.0% | NEUTRAL | |tput| < 2.0% or p=1.000 >= 0.01 |
| zmscore128* | ZMSCORE Z:__rand_int__ m:__rand_int__ m: | 5/5 | 55,616 | 53,652 | -3.53% | 0.008 | 0.006/0.008 | 1.303/1.343 | +3.1% | LOSS | tput -3.5%, p=0.008 |
| zmscore16-p16* | ZMSCORE Z:__rand_int__ m:__rand_int__ m: | 5/5 | 374,376 | 355,108 | -5.15% | 0.008 | 0.001/0.016 | 2.415/2.527 | +4.6% | LOSS | tput -5.1% <= -5.0% |

### fb3: v3 vs v2
| workload | test | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | p99 delta | verdict | why |
|---|---|---|---|---|---|---|---|---|---|---|---|
| hmget128* | HMGET H:__rand_int__ f:__rand_int__ f:__ | 5/5 | 48,439 | 48,898 | +0.95% | 0.151 | 0.014/0.004 | 1.447/1.447 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.151 >= 0.01 |
| hmget16-p16* | HMGET H:__rand_int__ f:__rand_int__ f:__ | 5/5 | 322,756 | 317,932 | -1.49% | 0.016 | 0.008/0.014 | 2.767/2.815 | +1.7% | NEUTRAL | |tput| < 2.0% or p=0.016 >= 0.01 |
| hmget8* | HMGET H:__rand_int__ f:__rand_int__ f:__ | 5/5 | 180,747 | 175,313 | -3.01% | 0.222 | 0.023/0.018 | 0.487/0.479 | -1.6% | NEUTRAL | |tput| < 2.0% or p=0.222 >= 0.01 |
| lpush | LPUSH l:__rand_int__ __data__ | 5/5 | 210,404 | 209,747 | -0.31% | 0.841 | 0.027/0.032 | 0.383/0.383 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.841 >= 0.01 |
| smismember128* | SMISMEMBER S:__rand_int__ m:__rand_int__ | 5/5 | 61,607 | 60,994 | -1.00% | 0.310 | 0.022/0.010 | 1.207/1.215 | +0.7% | NEUTRAL | |tput| < 2.0% or p=0.310 >= 0.01 |
| zmscore128* | ZMSCORE Z:__rand_int__ m:__rand_int__ m: | 5/5 | 53,862 | 53,652 | -0.39% | 0.548 | 0.009/0.008 | 1.343/1.343 | +0.0% | NEUTRAL | |tput| < 2.0% or p=0.548 >= 0.01 |
| zmscore16-p16* | ZMSCORE Z:__rand_int__ m:__rand_int__ m: | 5/5 | 360,912 | 355,108 | -1.61% | 0.056 | 0.010/0.016 | 2.487/2.527 | +1.6% | NEUTRAL | |tput| < 2.0% or p=0.056 >= 0.01 |

fb2's smismember128 WIN (+3.1%) did not reproduce on fb3's hosts (+1.2%, p=0.22).

## Commands

```
~/perf-valkey/kit/bin/budget.sh 6.48
./run-ab.sh pv-fbpf-1209-0741    # up, setup base/v2, ab.sh fb x5; fb2 x5 and the prof bench ran via its hold hook
./run-ab3.sh pv-fbv3-1209-0928   # up, setup base/v2/v3, fb3 x5
verdict.py $(cat ab.files)  --targets smismember8,hmget8,zmscore8,smismember16,hmget16,zmscore16
verdict.py $(cat ab2.files) --targets smismember128,hmget128,zmscore128,smismember16-p16,hmget16-p16,zmscore16-p16
verdict.py $(cat ab3.files) [--cand cand2 | --base cand --cand cand2] --targets smismember128,hmget128,zmscore128,hmget16-p16,zmscore16-p16,hmget8
```

## Correctness

- `make`: no warnings (v2, v3).
- `make -C src test-unit` (gtest from /usr/local, GTEST_CFLAGS/GTEST_LIBS by hand): 991 passed, v2 and v3.
- `./runtest --clients 4 --single unit/type/hash --single unit/type/set --single unit/type/zset
  --single unit/geo --single unit/hashexpire`: 1190 passed, 0 failed, v2 and v3.
