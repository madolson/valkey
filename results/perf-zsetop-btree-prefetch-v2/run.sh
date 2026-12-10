#!/usr/bin/env bash
# Driver: run.sh RUN BASESHA CANDSHA PREFIX PROF. up, setup, discarded warm-up <prefix>-w, 10 A/B
# rounds <prefix>-r1..r10 (pre-registered, README.md), then if PROF=1 a 60 s profile bench per
# variant (zinter2, zunion2; srvperf 30 s from 20 s in), collect, down.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 BASESHA=$2 CANDSHA=$3 P=$4 PROF=$5
D=/home/matolson/perf-valkey/results/perf-zsetop-btree-prefetch-v2; export STAGE=perf-zsetop-btree-prefetch-v2
trap 'vph down --run-id "$RUN"' EXIT
vph up $D/pv-zs.yaml --run-id "$RUN" || exit 1
vph setup $D/pv-zs.yaml --run-id "$RUN" \
  --set build.variants.base.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.base.valkey.ref=$BASESHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$CANDSHA || exit 1
echo SETUPDONE
vph run $D/pv-zs.yaml --run-id "$RUN" --bench-id $P-w --set 'benchmark.variants=[base,cand]'
cp ~/.vph/runs/$RUN/results/$P-w/results.json $D/$P-w.results.json 2>/dev/null
echo WARMUP-DONE
$BASE/kit/bin/ab.sh "$RUN" $D/pv-zs.yaml $P 10 > $D/$P.files
for f in $(cat $D/$P.files); do cp "$f" "$D/$(basename "$(dirname "$f")").results.json"; done
echo ABDONE
prof() {  # prof VARIANT
  local V=$1 bench=prof-$1 log=$D/prof-$1.log
  vph run $D/pv-zs-prof.yaml --run-id "$RUN" --bench-id "$bench" --set "benchmark.variants=[$V]" --set benchmark.duration_s=60 > "$log" 2>&1 &
  local vp=$!
  for w in zinter2 zunion2; do
    until grep -q "$V/$w (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
    ($BASE/kit/bin/srvperf.sh "$RUN" "$bench-$w" 30 20 || echo "srvperf $V $w failed") &
  done
  wait
  cp ~/.vph/runs/$RUN/results/$bench/results.json $D/$bench.results.json 2>/dev/null
  echo PROF-DONE $V
}
[ "$PROF" = 1 ] && { prof base; prof cand; }
vph collect --run-id "$RUN"
echo ALLDONE
