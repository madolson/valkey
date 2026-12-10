#!/usr/bin/env bash
# Driver: up, setup, discarded warm-up round zl-w, 10 pre-registered A/B rounds, then profiles
# (base and cand: zinter2, zunion2, zdiff2), collect, down.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 ROUNDS=10
D=/home/matolson/perf-valkey/wt/zuinext-partial-clear/results/perf-zuinext-partial-clear; export STAGE=perf-zuinext-partial-clear
BASESHA=1f19559c9d82724caf98beba7a0a07e5780642cc
CANDSHA=c7218cddcbdfdc0f41b098e3a4bcdfb446266635
trap 'vph down --run-id "$RUN"' EXIT
vph up $D/pv-zl.yaml --run-id "$RUN" || exit 1
vph setup $D/pv-zl.yaml --run-id "$RUN" \
  --set build.variants.base.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.base.valkey.ref=$BASESHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$CANDSHA || exit 1
echo SETUPDONE
vph run $D/pv-zl.yaml --run-id "$RUN" --bench-id zl-w --set 'benchmark.variants=[base,cand]'
cp ~/.vph/runs/$RUN/results/zl-w/results.json $D/zl-w.results.json 2>/dev/null
echo WARMUP-DONE
$BASE/kit/bin/ab.sh "$RUN" $D/pv-zl.yaml zl $ROUNDS > $D/zl.files
for f in $(cat $D/zl.files); do cp "$f" "$D/$(basename "$(dirname "$f")").results.json"; done
echo ABDONE
[ -f $D/noprof ] && { echo NOPROF; vph collect --run-id "$RUN"; exit 0; }
prof() {  # prof VARIANT ; captures start 20 s into each workload, in spec order (as pv-zila-1210-0952)
  local V=$1 bench=prof-$1 log=$D/prof-$1.log
  vph run $D/pv-zl-prof.yaml --run-id "$RUN" --bench-id "$bench" --set "benchmark.variants=[$V]" --set benchmark.duration_s=60 > "$log" 2>&1 &
  local vp=$!
  for w in zinter2 zunion2 zdiff2; do
    until grep -q "$V/$w (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
    ($BASE/kit/bin/srvperf.sh "$RUN" "$bench-$w" 30 20 || echo "srvperf $V $w failed") &
  done
  wait
  cp ~/.vph/runs/$RUN/results/$bench/results.json $D/$bench.results.json 2>/dev/null
  echo PROF-DONE $V
}
prof base
prof cand
vph collect --run-id "$RUN"
echo ALLDONE
