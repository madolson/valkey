#!/usr/bin/env bash
# run2.sh RUN: continuation of run.sh on the same hosts. run.sh's setup used the dt spec, so the
# loadgen had no cachecannon and both cc profiles failed (KeyError 'cachecannon'). run.sh was
# SIGKILLed after the zl profiles (its ctxdt-r1 round was cut during fill, no results; that bench
# id is abandoned). This: vph setup with the cc spec (resumable; adds cachecannon), the cc profiles,
# then the 3 context-only throughput rounds per spec under new bench prefixes tp<spec>.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1
D=$BASE/results/perf-reprofile-stacked-heads; export STAGE=perf-reprofile-stacked-heads
BASESHA=e0f56bca209b86899bb434ba7bdc18821fd050eb
CANDSHA=1a9464558a7400ad66ee747a0623513ee303db11
trap 'vph down --run-id "$RUN"' EXIT
sleep 90   # let the cut fill-dt on the loadgen finish
vph setup $D/rsh-cc.yaml --run-id "$RUN" \
  --set build.variants.base.valkey.ref=$BASESHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$CANDSHA || exit 1
echo "SETUP2DONE $(date -u +%H:%M)"
prof() {  # prof SPEC VARIANT DELAY wl,wl,...
  local spec=$1 V=$2 delay=$3 wls=$4 bench=prof-$1-$2 log=$D/prof-$1-$2.log
  vph run $D/rsh-$spec.yaml --run-id "$RUN" --bench-id "$bench" --set "benchmark.variants=[$V]" \
    --set benchmark.duration_s=60 > "$log" 2>&1 &
  local vp=$!
  for w in ${wls//,/ }; do
    until grep -q "$V/$w (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
    ($BASE/kit/bin/srvperf.sh "$RUN" "$bench-$w" 30 $delay || echo "srvperf $V $w failed") &
    sleep 30
  done
  wait
  cp ~/.vph/runs/$RUN/results/$bench/results.json $D/$bench.results.json 2>/dev/null
  echo "PROF-DONE $spec $V $(date -u +%H:%M)"
}
for V in base cand; do prof cc2 $V 25 mix-p1,mix-p16; done
echo "PROFS-DONE $(date -u +%H:%M)"
for s in dt cc zl; do
  $BASE/kit/bin/ab.sh "$RUN" $D/rsh-$s.yaml tp$s 3 > $D/tp$s.files || echo "ab $s failed"
  for f in $(cat $D/tp$s.files); do [ -f "$f" ] && cp "$f" "$D/$(basename "$(dirname "$f")").results.json"; done
  echo "AB-DONE $s $(date -u +%H:%M)"
done
vph collect --run-id "$RUN"
vph ls
echo ALLDONE
