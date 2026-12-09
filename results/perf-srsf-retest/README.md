# srsf-retest: NEUTRAL

Pre-registered retest of `perf-setop-reply-sync-free` (HYPOTHESES.md row 36). Base
`c436cab4af62d73be3b8ff4ddf8e13ca08a65788` (= upstream/unstable at start), cand
`89a1975ac593a29e2a6fa0d0d342dc6fffce467b`. This branch is that commit plus this directory.

Design fixed before data: fresh hosts, spec and fill from `results/perf-setop-reply-sync-free`
(`pv-srsf.yaml`, `fill_fb.py`, copied unchanged), one discarded warm-up round `w-r1`, then 10
alternating rounds `rt-r1..10`, judged once. No extension, no second A/B.

Run `pv-srsfrt-1209-1244` (c7i.4xlarge server, c7i.8xlarge loadgen, us-west-2a, cluster).

## Verdict: `verdict.py rt-r{1..10} --targets zunion2,zinter2,sunion2`

| workload | n base/cand | base ops/s | cand ops/s | delta | p | CoV base/cand | p99 ms base/cand | verdict |
|---|---|---|---|---|---|---|---|---|
| zunion2* | 10/10 | 1,513 | 1,563 | +3.26% | 0.105 | 0.030/0.033 | 33.327/32.199 | NEUTRAL |
| zinter2* | 10/10 | 3,353 | 3,412 | +1.74% | 0.105 | 0.031/0.032 | 15.219/14.959 | NEUTRAL |
| sunion2* | 10/10 | 2,781 | 2,800 | +0.69% | 0.165 | 0.040/0.033 | 18.199/17.943 | NEUTRAL |
| sdiff2 | 10/10 | 5,785 | 5,685 | -1.72% | 0.043 | 0.033/0.035 | 8.915/8.987 | NEUTRAL |
| smembers | 10/10 | 17,048 | 16,934 | -0.67% | 0.684 | 0.054/0.048 | 3.631/3.679 | NEUTRAL |
| lpush | 10/10 | 193,156 | 192,479 | -0.35% | 0.912 | 0.062/0.033 | 0.435/0.439 | NEUTRAL |

Overall NEUTRAL. Full table: `pv-srsfrt-1209-1244/rt.verdict.md`. Drift: none.

## Host step-down mid-run (observed, not judged)

Every workload, both variants, dropped ~6% from round 7 (cand half) on: zunion2 base 1,513-1,527
in r1-r6, 1,418-1,438 in r8-r10; smembers 17.0-17.5k to 15.1-15.8k. Pooled CoV rose to 3-6%, so
a ~3% shift cannot reach p < 0.01. Within each round (same hosts, minutes apart), cand/base
(`pv-srsfrt-1209-1244/paired-informational.txt`; informational, not the verdict):

| workload | cand > base | median paired delta |
|---|---|---|
| zunion2 | 9/10 | +3.54% |
| zinter2 | 9/10 | +1.95% |
| sunion2 | 9/10 | +1.72% |
| sdiff2 | 0/10 | -1.59% |
| smembers | 5/10 | +0.19% |
| lpush | 4/10 | -0.71% |

Inferred: the candidate helps ZUNION ~3% and costs SDIFF ~1.6%. Neither meets the rule on this run.

## Commands

```
results/perf-srsf-retest/run-rt.sh pv-srsfrt-1209-1244   # up, setup, ab.sh w 1, ab.sh rt 10, down
kit/bin/verdict.py rt-r{1..10}.results.json --targets zunion2,zinter2,sunion2
```

## Correctness

`make` at 89a1975ac: no warnings. `./runtest --single unit/type/zset --single unit/lazyfree
--clients 4 --baseport 23400`: 393 passed, 0 failed.
