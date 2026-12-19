#!/usr/bin/env bash
# driver.sh RUN BASESHA CANDSHA: #273 with the CLIENT KILL fix vs upstream base, pv-cc (cachecannon,
# io-threads 1): mix-p1, big-4k (targets), mix-p16 (control). Warm-up round cc-w (both variants,
# discarded), then 10 rounds cc-r1..10 (planned up front, as #273's v2 run). Then commands from
# ./next ("prof SPEC BENCH VARIANT wl,wl", "down"). Hard stop at 20:55 UTC (Midway ends 21:20).
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 BSHA=$2 CSHA=$3
S=$BASE/docs/specs/pv-cc.yaml; OUT=$BASE/results/perf-mainthread-batch-fix; cd "$OUT"
STOPAT=$(date -d '2026-12-09 20:55:00 UTC' +%s)
trap 'vph down --run-id "$RUN"' EXIT
vph up "$S" --run-id "$RUN" --set topology.ttl_hours=3 || exit 1
vph setup "$S" --run-id "$RUN" --set build.variants.base.valkey.ref=$BSHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$CSHA || exit 1
vph run "$S" --run-id "$RUN" --bench-id cc-w --set 'benchmark.variants=[base,cand]' || echo "warm-up failed"
echo WARMUP-DONE
for r in $(seq 1 10); do
  [ "$(date +%s)" -lt "$STOPAT" ] || { echo "STOPAT before round $r"; break; }
  if [ $((r % 2)) = 1 ]; then o='[base,cand]'; else o='[cand,base]'; fi
  vph run "$S" --run-id "$RUN" --bench-id cc-r$r --set "benchmark.variants=$o" || echo "round $r failed"
  f=$HOME/.vph/runs/$RUN/results/cc-r$r/results.json; [ -f "$f" ] && cp "$f" "$OUT/cc-r$r.results.json"
  echo "ROUND-DONE $r $(date -u +%H:%M)"
done
for r in $(seq 1 10); do [ -f "$OUT/cc-r$r.results.json" ] && echo "$OUT/cc-r$r.results.json"; done > cc.files
f=$HOME/.vph/runs/$RUN/results/cc-w/results.json; [ -f "$f" ] && cp "$f" "$OUT/cc-w.results.json"
echo PHASE1-DONE
deadline=$(( $(date +%s) + 900 ))
prof() { spec=$1 bench=$2 var=$3 wls=$4; log=$OUT/$bench.log
  vph run "$BASE/docs/specs/$spec.yaml" --run-id "$RUN" --bench-id "$bench" --set "benchmark.variants=[$var]" \
    --set benchmark.duration_s=60 > "$log" 2>&1 & vp=$!
  for w in ${wls//,/ }; do
    until grep -q "$var/$w (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
    ( $BASE/kit/bin/srvperf.sh "$RUN" "$bench-$w" 30 20 || echo "srvperf $w failed" ) &
    sleep 30
  done; wait; echo "PROF-DONE $bench"; }
while [ "$(date +%s)" -lt "$deadline" ] && [ "$(date +%s)" -lt "$STOPAT" ]; do
  if [ -s next ]; then cmd=$(head -1 next); sed -i 1d next; echo "CMD $cmd"
    set -- $cmd
    case $1 in prof) shift; prof "$@";; down) break;; esac
    deadline=$(( $(date +%s) + 900 ))
  else sleep 10; fi
done
vph ls; echo DRIVER-DONE
