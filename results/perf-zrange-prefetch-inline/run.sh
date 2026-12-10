#!/usr/bin/env bash
# Driver: up, setup, warm-up round (discarded), 10 A/B rounds, profile cand and base, collect, down.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1
D=/home/matolson/perf-valkey/results/perf-zrange-prefetch-inline; export STAGE=perf-zrange-prefetch-inline
BASESHA=6b4cbd814caf9edc6b5ec5c61160c270412ecda3 CANDSHA=003510bc337ba5987cde750f09329b8055d30688
trap 'vph down --run-id "$RUN"' EXIT
vph up $D/pv-zr.yaml --run-id "$RUN" || exit 1
vph setup $D/pv-zr.yaml --run-id "$RUN" \
  --set build.variants.base.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.base.valkey.ref=$BASESHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$CANDSHA || exit 1
echo SETUPDONE $(date -u +%H:%M)
vph run $D/pv-zr.yaml --run-id "$RUN" --bench-id zr-w --set 'benchmark.variants=[base,cand]'
echo WARMUP-DONE $(date -u +%H:%M)
$BASE/kit/bin/ab.sh "$RUN" $D/pv-zr.yaml zr 10 > $D/zr.files
for f in $(cat $D/zr.files); do cp "$f" "$D/$(basename "$(dirname "$f")").results.json"; done
echo ABDONE $(date -u +%H:%M)
prof() {  # prof VARIANT
  local V=$1 bench=prof-$1 log=$D/prof-$1.log
  vph run $D/pv-zr-prof.yaml --run-id "$RUN" --bench-id "$bench" --set "benchmark.variants=[$V]" --set benchmark.duration_s=60 > "$log" 2>&1 &
  local vp=$!
  until grep -q "$V/zrange100 (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
  $BASE/kit/bin/srvperf.sh "$RUN" "$bench-zrange100" 30 20 || echo "srvperf $V failed"
  wait $vp
  cp ~/.vph/runs/$RUN/results/$bench/results.json $D/$bench.results.json 2>/dev/null
  echo PROF-DONE $V $(date -u +%H:%M)
}
prof cand
prof base
vph collect --run-id "$RUN"
echo ALLDONE $(date -u +%H:%M)
