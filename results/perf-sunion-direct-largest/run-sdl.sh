#!/usr/bin/env bash
# run-sdl.sh RUN ROUNDS: 3-variant A/B (base = #270 83b4f9176, cand = v1 presize-sum, cand2 = v2 direct-largest)
# on pv-dt-sunion-dl, order rotated per round, then a profiling bench of base, cand and cand2 under sunion
# (60 s each, srvperf 30 s at +20 s).
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 N=$2
S=$BASE/docs/specs; OUT=$BASE/results/perf-sunion-direct-largest/$RUN; mkdir -p "$OUT"
export STAGE=perf-sunion-direct-largest
M=https://github.com/madolson/valkey.git
trap 'vph down --run-id "$RUN"' EXIT
vph up "$S/pv-dt-sunion-dl.yaml" --run-id "$RUN" || exit 1
vph setup "$S/pv-dt-sunion-dl.yaml" --run-id "$RUN" \
  --set build.variants.base.valkey.repo=$M --set build.variants.base.valkey.ref=83b4f91764d1fa134a4ec283eb27302b246a13bf \
  --set build.variants.cand.valkey.repo=$M --set build.variants.cand.valkey.ref=ccef285b75654e7ea549d0cdc347263c4beeb10a \
  --set build.variants.cand2.valkey.repo=$M --set build.variants.cand2.valkey.ref=dfe1f2a3bd0a298f5ed93ef1f1e1a86fc48d3a61 || exit 1
orders=('[base,cand,cand2]' '[cand2,cand,base]' '[cand,cand2,base]' '[base,cand2,cand]' '[cand2,base,cand]' '[cand,base,cand2]')
: > "$OUT/sdl.files"
for r in $(seq 1 "$N"); do
  o=${orders[$(( (r-1) % 6 ))]}
  vph run "$S/pv-dt-sunion-dl.yaml" --run-id "$RUN" --bench-id "sdl-r$r" --set "benchmark.variants=$o" || echo "round $r failed"
  f=$HOME/.vph/runs/$RUN/results/sdl-r$r/results.json
  echo "$f" >> "$OUT/sdl.files"; [ -f "$f" ] && cp "$f" "$OUT/sdl-r$r.results.json"
done
echo ROUNDS-DONE
log=$OUT/prof.log
vph run "$S/pv-dt-sunion-dl-prof.yaml" --run-id "$RUN" --bench-id prof --set 'benchmark.variants=[base,cand,cand2]' \
  --set benchmark.duration_s=60 > "$log" 2>&1 &
vp=$!
for v in base cand cand2; do
  for w in sunion sunion3; do
    until grep -q "$v/$w (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
    ( $BASE/kit/bin/srvperf.sh "$RUN" "prof-$v-$w" 30 20 || echo "srvperf $v $w failed" ) &
    sleep 30
  done
done
wait
vph ls
echo RUN-DONE
