#!/usr/bin/env bash
# run-smsv2.sh RUN ROUNDS: row 41 A/B, base = #274 head c3942696, cand = perf-sunion-mixed-store-v2 0c343814 (v2, pre-registered in PREREG-v2.md).
# One discarded warm-up round (sms-w), ROUNDS rounds alternating order (ab.sh), then a profiling bench of
# base and cand under sunionmix and sunionmix3 (60 s each, srvperf 30 s at +20 s).
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 N=$2
S=$BASE/docs/specs; OUT=$BASE/results/perf-sunion-mixed-store/$RUN; mkdir -p "$OUT"
export STAGE=perf-sunion-mixed-store
M=https://github.com/madolson/valkey.git
trap 'vph down --run-id "$RUN"' EXIT
vph up "$S/pv-dt-sms.yaml" --run-id "$RUN" || exit 1
vph setup "$S/pv-dt-sms.yaml" --run-id "$RUN" \
  --set build.variants.base.valkey.repo=$M --set build.variants.base.valkey.ref=c3942696755f57052f1df671e96fa6a301f9f747 \
  --set build.variants.cand.valkey.repo=$M --set build.variants.cand.valkey.ref=0c3438149cc386f527aa968354932ad6b36f3f6f || exit 1
vph run "$S/pv-dt-sms.yaml" --run-id "$RUN" --bench-id smsv2-w --set 'benchmark.variants=[base,cand]' || echo "warm-up failed"
echo WARMUP-DONE
$BASE/kit/bin/ab.sh "$RUN" "$S/pv-dt-sms.yaml" smsv2 "$N" > "$OUT/smsv2.files"
for f in $(cat "$OUT/smsv2.files"); do b=$(basename $(dirname $f)); [ -f "$f" ] && cp "$f" "$OUT/$b.results.json"; done
echo ROUNDS-DONE
log=$OUT/prof.log
vph run "$S/pv-dt-sms-prof.yaml" --run-id "$RUN" --bench-id prof --set 'benchmark.variants=[base,cand]' \
  --set benchmark.duration_s=60 > "$log" 2>&1 &
vp=$!
for v in base cand; do
  for w in sunionmix sunionmix3; do
    until grep -q "$v/$w (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
    ( $BASE/kit/bin/srvperf.sh "$RUN" "prof-$v-$w" 30 20 || echo "srvperf $v $w failed" ) &
    sleep 30
  done
done
wait
vph ls
echo RUN-DONE
