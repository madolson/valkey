#!/usr/bin/env bash
# Driver: up, setup, profiles (base zunion2+zunionstore2 as the gate, cand zunion2+zunionstore2 to
# show the bulk-load path runs), wait for go flag (file "go": round count, or "stop"), discarded
# warm-up round zs-w, A/B rounds, collect, down.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 CANDSHA=$2
D=/home/matolson/perf-valkey/wt/zset-bulk-load/results/perf-zset-bulk-load; export STAGE=perf-zset-bulk-load
BASESHA=6b4cbd814caf9edc6b5ec5c61160c270412ecda3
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
n=0; while [ ! -f $D/go ] && [ ! -f $D/stop ] && [ $n -lt 180 ]; do sleep 10; n=$((n+1)); done
[ -f $D/go ] || { echo NO-GO; exit 0; }
ROUNDS=$(cat $D/go)
vph run $D/pv-zs.yaml --run-id "$RUN" --bench-id zs-w --set 'benchmark.variants=[base,cand]'
cp ~/.vph/runs/$RUN/results/zs-w/results.json $D/zs-w.results.json 2>/dev/null
echo WARMUP-DONE
$BASE/kit/bin/ab.sh "$RUN" $D/pv-zs.yaml zs $ROUNDS > $D/zs.files
for f in $(cat $D/zs.files); do cp "$f" "$D/$(basename "$(dirname "$f")").results.json"; done
echo ABDONE
vph collect --run-id "$RUN"
echo ALLDONE
