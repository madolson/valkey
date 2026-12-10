#!/usr/bin/env bash
# Driver (copied from perf-zset-bulk-load-other-paths): up, setup, profiles of restore and
# restore-ties per variant (cand: show the integer score compare runs), wait for go flag (file "go": round count, or "stop"), discarded warm-up round zl-w,
# A/B rounds, collect, down.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 CANDSHA=$2
D=/home/matolson/perf-valkey/results/perf-zset-load-order-check-score; export STAGE=perf-zset-load-order-check-score
BASESHA=c1c70c939d2eea9b99aa6416cacf3813bc3839f7
trap 'vph down --run-id "$RUN"' EXIT
vph up $D/pv-zl.yaml --run-id "$RUN" || exit 1
vph setup $D/pv-zl.yaml --run-id "$RUN" \
  --set build.variants.base.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.base.valkey.ref=$BASESHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$CANDSHA || exit 1
echo SETUPDONE
prof() {  # prof VARIANT
  local V=$1 bench=prof-$1 log=$D/prof-$1.log
  vph run $D/pv-zl-prof.yaml --run-id "$RUN" --bench-id "$bench" --set "benchmark.variants=[$V]" --set benchmark.duration_s=60 > "$log" 2>&1 &
  local vp=$!
  until grep -q "$V/restore (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
  # DUMP of the 10000 zsets (~10 s) and the 5 s warm-up come first; 60 s counted after them.
  ($BASE/kit/bin/srvperf.sh "$RUN" "$bench-restore" 30 25 || echo "srvperf $V failed") &
  until grep -q "$V/restore-ties (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
  ($BASE/kit/bin/srvperf.sh "$RUN" "$bench-restore-ties" 30 25 || echo "srvperf $V ties failed") &
  wait
  cp ~/.vph/runs/$RUN/results/$bench/results.json $D/$bench.results.json 2>/dev/null
  echo PROF-DONE $V
}
prof base
prof cand
n=0; while [ ! -f $D/go ] && [ ! -f $D/stop ] && [ $n -lt 180 ]; do sleep 10; n=$((n+1)); done
[ -f $D/go ] || { echo NO-GO; exit 0; }
ROUNDS=$(cat $D/go)
vph run $D/pv-zl.yaml --run-id "$RUN" --bench-id zl-w --set 'benchmark.variants=[base,cand]'
cp ~/.vph/runs/$RUN/results/zl-w/results.json $D/zl-w.results.json 2>/dev/null
echo WARMUP-DONE
$BASE/kit/bin/ab.sh "$RUN" $D/pv-zl.yaml zl $ROUNDS > $D/zl.files
for f in $(cat $D/zl.files); do cp "$f" "$D/$(basename "$(dirname "$f")").results.json"; done
echo ABDONE
vph collect --run-id "$RUN"
echo ALLDONE
