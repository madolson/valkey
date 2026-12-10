#!/usr/bin/env bash
# run-sb.sh RUN ROUNDS: 3-variant A/B (base, presize, cand) on pv-dt-sunion-borrow, rotating order
# per round, then a profiling bench of presize and cand under sunion (60 s each, srvperf 30 s at +20 s).
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 N=$2
S=$BASE/docs/specs; OUT=$BASE/results/perf-sunion-borrow/$RUN; mkdir -p "$OUT"
export STAGE=perf-sunion-borrow
BASESHA=c436cab4af62d73be3b8ff4ddf8e13ca08a65788
trap 'vph down --run-id "$RUN"' EXIT
vph up "$S/pv-dt-sunion-borrow.yaml" --run-id "$RUN" || exit 1
vph setup "$S/pv-dt-sunion-borrow.yaml" --run-id "$RUN" \
  --set build.variants.base.valkey.ref=$BASESHA \
  --set build.variants.presize.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.presize.valkey.ref=perf-sunion-borrow-presize \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=perf-sunion-borrow || exit 1
orders=('[base,presize,cand]' '[cand,presize,base]' '[presize,cand,base]' '[base,cand,presize]' '[cand,base,presize]' '[presize,base,cand]')
: > "$OUT/sb.files"
for r in $(seq 1 "$N"); do
  o=${orders[$(( (r-1) % 6 ))]}
  vph run "$S/pv-dt-sunion-borrow.yaml" --run-id "$RUN" --bench-id "sb-r$r" --set "benchmark.variants=$o" || echo "round $r failed"
  f=$HOME/.vph/runs/$RUN/results/sb-r$r/results.json
  echo "$f" >> "$OUT/sb.files"; [ -f "$f" ] && cp "$f" "$OUT/sb-r$r.results.json"
done
echo ROUNDS-DONE
log=$OUT/prof.log
vph run "$S/pv-dt-sunion-borrow-prof.yaml" --run-id "$RUN" --bench-id prof --set 'benchmark.variants=[presize,cand]' \
  --set benchmark.duration_s=60 > "$log" 2>&1 &
vp=$!
for v in presize cand; do
  until grep -q "$v/sunion (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
  ( $BASE/kit/bin/srvperf.sh "$RUN" "prof-$v-sunion" 30 20 || echo "srvperf $v failed" ) &
  sleep 30
done
wait
vph ls
echo RUN-DONE
