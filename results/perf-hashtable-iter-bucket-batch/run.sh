#!/usr/bin/env bash
# Driver: up, setup, warm-up dt-w, 10 A/B rounds, profiles (base, cand: sinter, sunion, smembers), collect, down.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 ROUNDS=10
D=/home/matolson/perf-valkey/wt/hashtable-iter-bucket-batch/results/perf-hashtable-iter-bucket-batch; export STAGE=perf-hashtable-iter-bucket-batch
BASESHA=e0f56bca209b86899bb434ba7bdc18821fd050eb
CANDSHA=dee25a07993ea601b4544651a41bc6b9ed014770
trap 'vph down --run-id "$RUN"' EXIT
vph up $D/pv-dt.yaml --run-id "$RUN" || exit 1
vph setup $D/pv-dt.yaml --run-id "$RUN" \
  --set build.variants.base.valkey.repo=https://github.com/valkey-io/valkey.git \
  --set build.variants.base.valkey.ref=$BASESHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$CANDSHA || exit 1
echo SETUPDONE
vph run $D/pv-dt.yaml --run-id "$RUN" --bench-id dt-w --set 'benchmark.variants=[base,cand]'
cp ~/.vph/runs/$RUN/results/dt-w/results.json $D/dt-w.results.json 2>/dev/null
echo WARMUP-DONE
$BASE/kit/bin/ab.sh "$RUN" $D/pv-dt.yaml dt $ROUNDS > $D/dt.files
for f in $(cat $D/dt.files); do cp "$f" "$D/$(basename "$(dirname "$f")").results.json"; done
echo ABDONE
[ -f $D/noprof ] && { echo NOPROF; vph collect --run-id "$RUN"; exit 0; }
prof() {
  local V=$1 bench=prof-$1 log=$D/prof-$1.log
  vph run $D/pv-dt-prof.yaml --run-id "$RUN" --bench-id "$bench" --set "benchmark.variants=[$V]" --set benchmark.duration_s=60 > "$log" 2>&1 &
  local vp=$!
  for w in sinter sunion smembers; do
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
