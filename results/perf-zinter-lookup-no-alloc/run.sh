#!/usr/bin/env bash
# Driver: up, setup, profiles (base and cand: zinter2, zunion2, zdiff2; gate and proof that the
# no-alloc path runs), discarded warm-up round zl-w, 10 pre-registered A/B rounds, collect, down.
# File "stop" in this directory before the warm-up skips the A/B.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 CANDSHA=$2 ROUNDS=10
D=/home/matolson/perf-valkey/wt/zinter-lookup-no-alloc/results/perf-zinter-lookup-no-alloc; export STAGE=perf-zinter-lookup-no-alloc
BASESHA=b9ad9bdd230ac971a63341571d069164f7300edb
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
[ -f $D/stop ] && { echo STOPPED; exit 0; }
vph run $D/pv-zl.yaml --run-id "$RUN" --bench-id zl-w --set 'benchmark.variants=[base,cand]'
cp ~/.vph/runs/$RUN/results/zl-w/results.json $D/zl-w.results.json 2>/dev/null
echo WARMUP-DONE
$BASE/kit/bin/ab.sh "$RUN" $D/pv-zl.yaml zl $ROUNDS > $D/zl.files
for f in $(cat $D/zl.files); do cp "$f" "$D/$(basename "$(dirname "$f")").results.json"; done
echo ABDONE
vph collect --run-id "$RUN"
echo ALLDONE
