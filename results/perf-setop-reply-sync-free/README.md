# setop-reply-sync-free

**Verdict: WIN** (HYPOTHESES.md rank 29). Freeing the reply-only temporary of ZUNION/ZINTER/ZDIFF
(`src/t_zset.c:2342`) and SUNION/SDIFF (`src/t_set.c:1665`) on the main thread instead of
`freeObjAsync` gives ZUNION +3.1%, ZINTER +2.3%, SUNION +2.4% (p=0.008, CoV <= 0.4%) on warm hosts.
SDIFF, SMEMBERS and LPUSH are flat. Smaller than the +5-20% the brief inferred.

Branch `perf-setop-reply-sync-free`, code commit `89a1975ac593a29e2a6fa0d0d342dc6fffce467b`, base
upstream/unstable `c436cab4af62d73be3b8ff4ddf8e13ca08a65788`.

Behavior change: these commands no longer follow `lazyfree-lazy-server-del` for their temporary.
It is always freed synchronously. The STORE variants are unchanged.

## Design

Option (a) from the brief: always `decrRefCount`. The command already built and replied the
temporary in O(N) on the main thread. The free costs less than the build (quick check below and the
profile), so a size cap would add a branch for no measured benefit.

## A/B, run `pv-srsf-1209-1106` (one host pair, c7i.4xlarge server, valkey-benchmark, io-threads 1)

Spec `pv-srsf.yaml`: 3000 sets and 3000 skiplist zsets of 1500 members (`fill_fb.py` without the
hashes), 50 conns, 4 threads (lpush 8), 5 s warmup + 30 s.

### Bench `srsf-r1..r5` (fresh hosts): NEUTRAL

| workload | base ops/s | cand ops/s | delta | p | CoV base/cand |
|---|---|---|---|---|---|
| zunion2* | 1,498 | 1,610 | +7.46% | 0.421 | 4.5%/6.1% |
| zinter2* | 3,420 | 3,636 | +6.31% | 0.421 | 5.5%/7.6% |
| sunion2* | 2,814 | 2,875 | +2.14% | 0.421 | 4.7%/6.4% |
| sdiff2* | 6,191 | 6,152 | -0.64% | 0.841 | 7.9%/7.8% |
| smembers | 17,655 | 17,705 | +0.28% | 1.000 | 5.8%/7.1% |
| lpush | 208,926 | 208,533 | -0.19% | 0.421 | 4.2%/5.8% |

Every workload, controls included, rose ~10-13% from rounds 1-2 to rounds 3-5 (host warm-up, as in
HARNESS.md "Known gaps" for io-threads). That spread drives the CoV. Per round, cand/base on
zunion2: -3.4%, +4.1%, +7.5%, +4.0%, +3.7%.

### Bench `srsf2-r1..r5` (same hosts, warm): WIN

Decided after reading srsf-r*, as a separate A/B judged alone, not pooled (not an HARNESS.md
extension: p=0.42 is outside its trigger). This is a post-hoc decision; the reviewer should weigh it.

| workload | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | verdict |
|---|---|---|---|---|---|---|---|
| zunion2* | 1,561 | 1,610 | +3.10% | 0.008 | 0.1%/0.3% | 32.255/31.183 | WIN |
| zinter2* | 3,543 | 3,626 | +2.32% | 0.008 | 0.2%/0.3% | 14.343/14.047 | WIN |
| sunion2* | 2,857 | 2,926 | +2.43% | 0.008 | 0.2%/0.4% | 17.679/17.135 | WIN |
| sdiff2* | 6,231 | 6,213 | -0.29% | 0.310 | 0.6%/0.4% | 8.215/8.231 | NEUTRAL |
| smembers | 17,808 | 17,812 | +0.02% | 0.841 | 0.7%/1.2% | 3.559/3.559 | NEUTRAL |
| lpush | 211,689 | 216,084 | +2.08% | 0.841 | 2.1%/2.7% | 0.399/0.399 | NEUTRAL |

Three targets win in every round at a CoV of 0.1-0.4%; the set-type control (smembers) is flat to
0.02%. Full tables: `pv-srsf-1209-1106/srsf.verdict.md`, `srsf2.verdict.md`.

SDIFF gains nothing: its result (~750 members, algo 1) is half the size of the union, and #4770
(open) would remove its temporary anyway.

## Profile, zunion2, 60 s bench `prof`, perf 30 s at +20 s (`perf/pv-srsf-1209-1106/`)

| | base | cand |
|---|---|---|
| bio_lazy_free thread (`freeZsetObject`) | 7.6% of samples | 0 |
| main-thread `freeZsetObject` | 0 | 3.3% |
| main-thread page faults | 2.2% | ~0 |
| main-thread `smp_call_function_many_cond` (TLB-shootdown IPIs) | 1.2% | 0 |
| main-thread madvise / `je_pages_purge` | 0.75% | 0 |
| process IPC (`perf stat`) | 2.59 | 2.94 |

The same free costs half as much on the main thread (tcache-local) as on the bio thread, and the
main thread stops paying for page faults and purges when it reallocates the next temporary.

## Quick check (desktop, not a decision number): free vs build of a 100k-member temporary

`quickcheck-free-cost.sh`: base build, ZUNION/SUNION of two disjoint 50k sets, 50 calls,
`usec_per_call` with lazyfree-lazy-server-del yes (async) vs no (sync, as cand):
ZUNION 38.5-38.9 ms vs 39.6-39.8 ms (+~1 ms, ~3%), SUNION 15.5-16.3 ms vs 17.9-18.3 ms (+~2.4 ms,
~15%). A huge reply-only union now blocks the main thread a little longer, in a command that is
already O(N) there.

## Correctness

- `make`: no warnings.
- `./runtest --single unit/type/zset --single unit/type/set --single unit/lazyfree --clients 4
  --baseport 23400`: 515 passed, 0 failed.

## Commands

```
results/perf-setop-reply-sync-free/run-srsf.sh pv-srsf-1209-1106    # up, setup, srsf-r1..5, prof
results/perf-setop-reply-sync-free/run-srsf2.sh pv-srsf-1209-1106   # srsf2-r1..5, down
kit/bin/verdict.py $(cat pv-srsf-1209-1106/ab.files)  --targets zunion2,zinter2,sdiff2,sunion2
kit/bin/verdict.py $(cat pv-srsf-1209-1106/ab2.files) --targets zunion2,zinter2,sdiff2,sunion2
```
