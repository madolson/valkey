#!/usr/bin/env bash
# Driver: up, setup, base profile (zrange100), wait for go/stop flag, warm-up round, 5 A/B rounds,
# cand profile, collect, down.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1
D=/home/matolson/perf-valkey/results/perf-zrange-fbtree-prefetch; export STAGE=perf-zrange-fbtree-prefetch
BASESHA=5e7b7f02de251093321e43179ada9f47f032cdc9 CANDSHA=3790c1ee93965764eab72a4be777d60935610101
trap 'vph down --run-id "$RUN"' EXIT
vph up $D/pv-zr.yaml --run-id "$RUN" || exit 1
vph setup $D/pv-zr.yaml --run-id "$RUN" \
  --set build.variants.base.valkey.ref=$BASESHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$CANDSHA || exit 1
echo SETUPDONE
prof() {  # prof VARIANT
  local V=$1 bench=prof-$1 log=$D/prof-$1.log
  vph run $D/pv-zr-prof.yaml --run-id "$RUN" --bench-id "$bench" --set "benchmark.variants=[$V]" --set benchmark.duration_s=60 > "$log" 2>&1 &
  local vp=$!
  until grep -q "$V/zrange100 (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
  $BASE/kit/bin/srvperf.sh "$RUN" "$bench-zrange100" 30 20 || echo "srvperf $V failed"
  wait $vp
  cp ~/.vph/runs/$RUN/results/$bench/results.json $D/$bench.results.json 2>/dev/null
  echo PROF-DONE $V
}
prof base
n=0; while [ ! -f $D/go ] && [ ! -f $D/stop ] && [ $n -lt 180 ]; do sleep 10; n=$((n+1)); done
[ -f $D/go ] || { echo NO-GO; exit 0; }
for o in '[base,cand]'; do vph run $D/pv-zr.yaml --run-id "$RUN" --bench-id zr-w --set "benchmark.variants=$o"; done
echo WARMUP-DONE
$BASE/kit/bin/ab.sh "$RUN" $D/pv-zr.yaml zr 5 > $D/zr.files
for f in $(cat $D/zr.files); do cp "$f" "$D/$(basename "$(dirname "$f")").results.json"; done
echo ABDONE
prof cand
vph collect --run-id "$RUN"
echo ALLDONE
