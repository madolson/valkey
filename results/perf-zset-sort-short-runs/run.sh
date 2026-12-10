#!/usr/bin/env bash
# zset-sort-short-runs driver (from results/perf-zset-bulk-load/run.sh): up, setup, profiles
# (base and cand zunion2+zunionstore2: shows the qsort share moves), discarded warm-up round zs-w,
# 10 A/B rounds (pre-registered), collect, down.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 CANDSHA=$2
D=/home/matolson/perf-valkey/wt/zset-sort-short-runs/results/perf-zset-sort-short-runs; export STAGE=perf-zset-sort-short-runs
BASESHA=85b8e4aac71ebbd6faa0813fd22b3f287ab9995c
ROUNDS=10
trap 'vph down --run-id "$RUN"' EXIT
vph up $D/pv-zs.yaml --run-id "$RUN" || exit 1
vph setup $D/pv-zs.yaml --run-id "$RUN" \
  --set build.variants.base.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.base.valkey.ref=$BASESHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$CANDSHA || exit 1
echo SETUPDONE
prof() {  # prof VARIANT
  local V=$1 bench=prof-$1 log=$D/prof-$1.log
  vph run $D/pv-zs-prof.yaml --run-id "$RUN" --bench-id "$bench" --set "benchmark.variants=[$V]" --set benchmark.duration_s=60 > "$log" 2>&1 &
  local vp=$!
  for w in zunion2 zunionstore2; do
    until grep -q "$V/$w (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
    ($BASE/kit/bin/srvperf.sh "$RUN" "$bench-$w" 30 20 || echo "srvperf $V $w failed") &
  done
  wait
  cp ~/.vph/runs/$RUN/results/$bench/results.json $D/$bench.results.json 2>/dev/null
  echo PROF-DONE $V
}
prof base
prof cand
vph run $D/pv-zs.yaml --run-id "$RUN" --bench-id zs-w --set 'benchmark.variants=[base,cand]'
cp ~/.vph/runs/$RUN/results/zs-w/results.json $D/zs-w.results.json 2>/dev/null
echo WARMUP-DONE
$BASE/kit/bin/ab.sh "$RUN" $D/pv-zs.yaml zs $ROUNDS > $D/zs.files
for f in $(cat $D/zs.files); do cp "$f" "$D/$(basename "$(dirname "$f")").results.json"; done
echo ABDONE
vph collect --run-id "$RUN"
echo ALLDONE
