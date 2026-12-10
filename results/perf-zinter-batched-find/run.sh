#!/usr/bin/env bash
# Driver: up, setup, base profile (zinter2), wait for go flag (file "go" holds the round count, 5 or
# 10, decided from the base profile before r1) or "stop", warm-up round zs-w, A/B rounds, cand
# profile, collect, down.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 CANDSHA=$2
D=/home/matolson/perf-valkey/wt/zinter-batched-find/results/perf-zinter-batched-find; export STAGE=perf-zinter-batched-find
BASESHA=6b4cbd814caf9edc6b5ec5c61160c270412ecda3
trap 'vph down --run-id "$RUN"' EXIT
vph up $D/pv-zi.yaml --run-id "$RUN" || exit 1
vph setup $D/pv-zi.yaml --run-id "$RUN" \
  --set build.variants.base.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.base.valkey.ref=$BASESHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$CANDSHA || exit 1
echo SETUPDONE
prof() {  # prof VARIANT
  local V=$1 bench=prof-$1 log=$D/prof-$1.log
  vph run $D/pv-zi-prof.yaml --run-id "$RUN" --bench-id "$bench" --set "benchmark.variants=[$V]" --set benchmark.duration_s=60 > "$log" 2>&1 &
  local vp=$!
  until grep -q "$V/zinter2 (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
  $BASE/kit/bin/srvperf.sh "$RUN" "$bench-zinter2" 30 20 || echo "srvperf $V failed"
  wait $vp
  cp ~/.vph/runs/$RUN/results/$bench/results.json $D/$bench.results.json 2>/dev/null
  echo PROF-DONE $V
}
prof base
n=0; while [ ! -f $D/go ] && [ ! -f $D/stop ] && [ $n -lt 180 ]; do sleep 10; n=$((n+1)); done
[ -f $D/go ] || { echo NO-GO; exit 0; }
ROUNDS=$(cat $D/go)
vph run $D/pv-zi.yaml --run-id "$RUN" --bench-id zi-w --set 'benchmark.variants=[base,cand]'
echo WARMUP-DONE
$BASE/kit/bin/ab.sh "$RUN" $D/pv-zi.yaml zi $ROUNDS > $D/zi.files
for f in $(cat $D/zi.files); do cp "$f" "$D/$(basename "$(dirname "$f")").results.json"; done
echo ABDONE
prof cand
vph collect --run-id "$RUN"
echo ALLDONE
