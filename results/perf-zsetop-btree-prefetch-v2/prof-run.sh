#!/usr/bin/env bash
# Profile-only run: prof-run.sh RUN BASESHA CANDSHA. One variant per bench, 120 s per workload (captures are sequential),
# srvperf 30 s from 20 s after each workload's "(run)" line, captures taken in spec order
# (zunion2, then zinter2) and one at a time.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 BASESHA=$2 CANDSHA=$3
D=/home/matolson/perf-valkey/results/perf-zsetop-btree-prefetch-v2; export STAGE=perf-zsetop-btree-prefetch-v2
trap 'vph down --run-id "$RUN"' EXIT
vph up $D/pv-zs-ttl2.yaml --run-id "$RUN" || exit 1
vph setup $D/pv-zs-ttl2.yaml --run-id "$RUN" \
  --set build.variants.base.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.base.valkey.ref=$BASESHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$CANDSHA || exit 1
echo SETUPDONE
prof() {
  local V=$1 bench=prof-$1 log=$D/prof2-$1.log
  vph run $D/pv-zs-prof.yaml --run-id "$RUN" --bench-id "$bench" --set "benchmark.variants=[$V]" --set benchmark.duration_s=120 > "$log" 2>&1 &
  local vp=$!
  for w in zunion2 zinter2; do
    until grep -q "$V/$w (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
    $BASE/kit/bin/srvperf.sh "$RUN" "$bench-$w" 30 20 || echo "srvperf $V $w failed"
  done
  wait
  cp ~/.vph/runs/$RUN/results/$bench/results.json $D/prof2-$V.results.json 2>/dev/null
  echo PROF-DONE $V
}
prof base; prof cand
echo ALLDONE
