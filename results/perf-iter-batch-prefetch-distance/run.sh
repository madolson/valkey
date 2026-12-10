#!/usr/bin/env bash
# Driver: up, setup, warm-up dt-w, 10 A/B rounds (no round starts after 20:15 UTC), profiles cand then base
# (sinter, sunion, smembers; skipped past 20:20 UTC), collect, down.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 ROUNDS=10
D=/home/matolson/perf-valkey/wt/iter-batch-prefetch-distance/results/perf-iter-batch-prefetch-distance; export STAGE=perf-iter-batch-prefetch-distance
BASESHA=e0f56bca209b86899bb434ba7bdc18821fd050eb
CANDSHA=4254145ab97db0e2c70dd0e1656840b326f8efac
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
: > $D/dt.files
for r in $(seq 1 $ROUNDS); do
  if [ "$(date -u +%H%M)" -ge 2015 ]; then echo "DEADLINE: stopped before round $r"; break; fi
  if [ $((r % 2)) = 1 ]; then order='[base,cand]'; else order='[cand,base]'; fi
  vph run $D/pv-dt.yaml --run-id "$RUN" --bench-id "dt-r$r" --set "benchmark.variants=$order"
  f=~/.vph/runs/$RUN/results/dt-r$r/results.json
  [ -f "$f" ] && { echo "$f" >> $D/dt.files; cp "$f" "$D/dt-r$r.results.json"; }
  echo "ROUND $r DONE $(date -u +%H:%M)"
done
echo ABDONE
[ -f $D/noprof ] && { echo NOPROF; vph collect --run-id "$RUN"; exit 0; }
prof() {
  local V=$1 bench=prof-$1 log=$D/prof-$1.log
  if [ "$(date -u +%H%M)" -ge 2020 ]; then echo "DEADLINE: no profile $V"; return; fi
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
prof cand
prof base
vph collect --run-id "$RUN"
echo ALLDONE
