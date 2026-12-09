#!/usr/bin/env bash
# driver.sh RUN BASESHA CANDSHA: up, setup, base-only profile of 80 B mix-p16 (+ encoding check),
# then wait for commands in $OUT/next ("ab SPEC BENCH N", "prof SPEC BENCH VARIANT wl,wl", "down").
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 BSHA=$2 CSHA=$3
OUT=$BASE/results/perf-embstr-value-prefetch; S=$OUT; cd "$OUT"
export STAGE=perf-embstr-value-prefetch
trap 'vph down --run-id "$RUN"' EXIT
vph up "$S/pv-cc-iot-80.yaml" --run-id "$RUN" --set topology.ttl_hours=4 || exit 1
vph setup "$S/pv-cc-iot-80.yaml" --run-id "$RUN" --set build.variants.base.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.base.valkey.ref=$BSHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$CSHA || exit 1
ab() { $BASE/kit/bin/ab.sh "$RUN" "$S/$1.yaml" "$2" "$3" > "$OUT/$2.files" || echo "ab $2 failed"
  for f in $(cat "$OUT/$2.files"); do [ -f "$f" ] && cp "$f" "$OUT/$(basename "$(dirname "$f")").results.json"; done; echo "AB-DONE $2 $(date -u +%H:%M)"; }
prof() { spec=$1 bench=$2 var=$3 wls=$4; log=$OUT/$bench.log
  vph run "$S/$spec.yaml" --run-id "$RUN" --bench-id "$bench" --set "benchmark.variants=[$var]" \
    --set benchmark.duration_s=60 > "$log" 2>&1 & vp=$!
  for w in ${wls//,/ }; do
    until grep -q "$var/$w (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
    ( $BASE/kit/bin/srvperf.sh "$RUN" "$bench-$w" 30 20 || echo "srvperf $w failed" ) &
    ( $OUT/encck.sh "$RUN" 5 > "$OUT/$bench-$w.encck.txt" 2>&1 || echo "encck $w failed" ) &
    sleep 30
  done; wait; echo "PROF-DONE $bench $(date -u +%H:%M)"; }
: no initial profile
echo PHASE1-DONE
deadline=$(( $(date +%s) + 3600 ))
while [ "$(date +%s)" -lt "$deadline" ]; do
  if [ -s next-iot ]; then cmd=$(head -1 next-iot); sed -i 1d next-iot; echo "CMD $cmd $(date -u +%H:%M)"
    set -- $cmd
    case $1 in ab) ab "$2" "$3" "$4";; prof) prof "$2" "$3" "$4" "$5";; down) break;; esac
    deadline=$(( $(date +%s) + 3600 ))
  else sleep 10; fi
done
vph ls; echo DRIVER-DONE
