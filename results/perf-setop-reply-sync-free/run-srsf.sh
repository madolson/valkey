#!/usr/bin/env bash
# run-srsf.sh RUN: base vs cand, 5 alternating rounds (srsf-r1..r5) on pv-srsf.yaml, then a
# profiling bench (base, cand) under zunion2 (60 s each, srvperf 30 s at +20 s), then holds up to
# 40 min: $FLAG.more runs rounds 6-10, $FLAG.done ends. vph down via trap.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1; D=$BASE/results/perf-setop-reply-sync-free; SPEC=$D/pv-srsf.yaml; FLAG=/tmp/$RUN
OUT=$D/$RUN; mkdir -p "$OUT"; export STAGE=perf-setop-reply-sync-free
BASESHA=c436cab4af62d73be3b8ff4ddf8e13ca08a65788; CAND=89a1975ac593a29e2a6fa0d0d342dc6fffce467b
trap 'vph down --run-id "$RUN"' EXIT
$BASE/kit/bin/budget.sh 6.48 || exit 3
vph up "$SPEC" --run-id "$RUN" || exit 1
vph setup "$SPEC" --run-id "$RUN" \
  --set build.variants.base.valkey.ref=$BASESHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$CAND || exit 1
$BASE/kit/bin/ab.sh "$RUN" "$SPEC" srsf 5 > "$OUT/ab.files"
for f in $(cat "$OUT/ab.files"); do b=$(basename $(dirname $f)); [ -f $f ] && cp $f "$OUT/$b.results.json"; done
echo ROUNDS-DONE
log=$OUT/prof.log
vph run "$D/pv-srsf-prof.yaml" --run-id "$RUN" --bench-id prof --set 'benchmark.variants=[base,cand]' > "$log" 2>&1 &
vp=$!
for v in base cand; do
  until grep -q "$v/zunion2 (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
  ( $BASE/kit/bin/srvperf.sh "$RUN" "prof-$v-zunion2" 30 20 || echo "srvperf $v failed" ) &
  sleep 30
done
wait
echo PROF-DONE
for i in $(seq 1 240); do
  [ -e $FLAG.done ] && break
  if [ -e $FLAG.more ]; then rm -f $FLAG.more
    for r in 6 7 8 9 10; do
      if [ $((r % 2)) = 1 ]; then order='[base,cand]'; else order='[cand,base]'; fi
      vph run "$SPEC" --run-id "$RUN" --bench-id "srsf-r$r" --set "benchmark.variants=$order"
      f=$HOME/.vph/runs/$RUN/results/srsf-r$r/results.json; [ -f $f ] && cp $f "$OUT/srsf-r$r.results.json"
    done; echo MORE-DONE; break; fi
  sleep 10
done
vph ls
echo END
