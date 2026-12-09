#!/usr/bin/env bash
# driver2.sh RUN BASESHA CANDSHA: re-setup (cand = v2) on the run driver.sh brought up; cc2 r1-5, dt r1-5, cc2 r6-10 (10 cc rounds planned up
# front: expected win ~ the mix-p1 MDE), then commands from $OUT/next ("ab SPEC BENCH N",
# "prof SPEC BENCH VARIANT wl,wl", "down").
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 BSHA=$2 CSHA=$3
S=$BASE/docs/specs; OUT=$BASE/results/perf-mainthread-batch-prefetch; cd "$OUT"
trap 'vph down --run-id "$RUN"' EXIT
# run already up (driver v1 launched it)
vph setup "$S/pv-cc.yaml" --run-id "$RUN" --set build.variants.base.valkey.ref=$BSHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$CSHA || exit 1
ab() { $BASE/kit/bin/ab.sh "$RUN" "$S/$1.yaml" "$2" "$3" > "$OUT/$2.files" || echo "ab $2 failed"
  for f in $(cat "$OUT/$2.files"); do [ -f "$f" ] && cp "$f" "$OUT/$(basename "$(dirname "$f")").results.json"; done; echo "AB-DONE $2 $3"; }
prof() { spec=$1 bench=$2 var=$3 wls=$4; log=$OUT/$bench.log
  vph run "$S/$spec.yaml" --run-id "$RUN" --bench-id "$bench" --set "benchmark.variants=[$var]" \
    --set benchmark.duration_s=60 > "$log" 2>&1 & vp=$!
  for w in ${wls//,/ }; do
    until grep -q "$var/$w (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
    ( $BASE/kit/bin/srvperf.sh "$RUN" "$bench-$w" 30 20 || echo "srvperf $w failed" ) &
    sleep 30
  done; wait; echo "PROF-DONE $bench"; }
ab pv-cc cc2 5
ab pv-dt-mtbp dt 5
ab pv-cc cc2 10
echo PHASE1-DONE
deadline=$(( $(date +%s) + 1800 ))
while [ "$(date +%s)" -lt "$deadline" ]; do
  if [ -s next ]; then cmd=$(head -1 next); sed -i 1d next; echo "CMD $cmd"
    set -- $cmd
    case $1 in ab) ab "$2" "$3" "$4";; prof) prof "$2" "$3" "$4" "$5";; down) break;; esac
    deadline=$(( $(date +%s) + 1800 ))
  else sleep 10; fi
done
vph ls; echo DRIVER-DONE
