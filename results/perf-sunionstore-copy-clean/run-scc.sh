#!/usr/bin/env bash
# run-scc.sh RUN ROUNDS: row 48 A/B, base = c98257dc3 (perf-sunion-mixed-store-presize), cand = d11dd64ab (perf-sunionstore-copy-clean).
# One discarded warm-up round (scc-w), ROUNDS rounds alternating order (ab.sh), then a profiling bench of
# base and cand under sunionstore (60 s each, srvperf 30 s at +20 s).
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 N=$2
S=$BASE/docs/specs; OUT=$BASE/results/perf-sunionstore-copy-clean/$RUN; mkdir -p "$OUT"
export STAGE=perf-sunionstore-copy-clean
M=https://github.com/madolson/valkey.git
trap 'vph down --run-id "$RUN"' EXIT
vph up "$S/pv-dt-scc.yaml" --run-id "$RUN" || exit 1
vph setup "$S/pv-dt-scc.yaml" --run-id "$RUN" \
  --set build.variants.base.valkey.repo=$M --set build.variants.base.valkey.ref=c98257dc3febf88189277a6108bc0e2c7f090651 \
  --set build.variants.cand.valkey.repo=$M --set build.variants.cand.valkey.ref=d11dd64ab2eae7b0fdd6b7bf16f1ccf404a50f7b || exit 1
vph run "$S/pv-dt-scc.yaml" --run-id "$RUN" --bench-id scc-w --set 'benchmark.variants=[base,cand]' || echo "warm-up failed"
echo WARMUP-DONE
$BASE/kit/bin/ab.sh "$RUN" "$S/pv-dt-scc.yaml" scc "$N" > "$OUT/scc.files"
for f in $(cat "$OUT/scc.files"); do b=$(basename $(dirname $f)); [ -f "$f" ] && cp "$f" "$OUT/$b.results.json"; done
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
