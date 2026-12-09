#!/usr/bin/env bash
# run-smssv2.sh RUN ROUNDS: row 40 A/B, base = perf-sunion-mixed-store-presize c98257dc, cand = perf-sunion-mixed-store 1c14bd44 (row 40 v2, PREREG-row40-v2.md).
# One discarded warm-up round (sms-w), ROUNDS rounds alternating order (ab.sh), then a profiling bench of
# base and cand under sunionstore (60 s each, srvperf 30 s at +20 s).
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 N=$2
S=$BASE/docs/specs; OUT=$BASE/results/perf-sunion-mixed-store/$RUN; mkdir -p "$OUT"
export STAGE=perf-sunion-mixed-store
M=https://github.com/madolson/valkey.git
trap 'vph down --run-id "$RUN"' EXIT
vph up "$S/pv-dt-smss.yaml" --run-id "$RUN" || exit 1
vph setup "$S/pv-dt-smss.yaml" --run-id "$RUN" \
  --set build.variants.base.valkey.repo=$M --set build.variants.base.valkey.ref=c98257dc3febf88189277a6108bc0e2c7f090651 \
  --set build.variants.cand.valkey.repo=$M --set build.variants.cand.valkey.ref=1c14bd44395b9a9e21432e071d1e42cf23cf1cb9 || exit 1
vph run "$S/pv-dt-smss.yaml" --run-id "$RUN" --bench-id smssv2-w --set 'benchmark.variants=[base,cand]' || echo "warm-up failed"
echo WARMUP-DONE
$BASE/kit/bin/ab.sh "$RUN" "$S/pv-dt-smss.yaml" smssv2 "$N" > "$OUT/smssv2.files"
for f in $(cat "$OUT/smssv2.files"); do b=$(basename $(dirname $f)); [ -f "$f" ] && cp "$f" "$OUT/$b.results.json"; done
echo ROUNDS-DONE
log=$OUT/prof.log
vph run "$S/pv-dt-smss-prof.yaml" --run-id "$RUN" --bench-id prof --set 'benchmark.variants=[base,cand]' \
  --set benchmark.duration_s=60 > "$log" 2>&1 &
vp=$!
for v in base cand; do
  for w in sunionstore; do
    until grep -q "$v/$w (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
    ( $BASE/kit/bin/srvperf.sh "$RUN" "prof-$v-$w" 30 20 || echo "srvperf $v $w failed" ) &
    sleep 30
  done
done
wait
vph ls
echo RUN-DONE
