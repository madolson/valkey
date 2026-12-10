#!/usr/bin/env bash
# run.sh RUN: reprofile-stacked-heads (HYPOTHESES.md row 82). Profile-only, no verdict.
# up (ttl 2.5 h), setup base = upstream e0f56bca2, cand = integration branch head; then profiles
# (60 s per workload, srvperf 30 s from 20 s in; 25 s for cachecannon, whose prefill runs inside
# the workload), base and cand interleaved per spec; then 3 context-only throughput rounds per spec.
# The profile benches run both variants before the first throughput round and stand in for the
# discarded warm-up round (the throughput rounds are context only, not a verdict).
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1
D=$BASE/results/perf-reprofile-stacked-heads; export STAGE=perf-reprofile-stacked-heads
BASESHA=e0f56bca209b86899bb434ba7bdc18821fd050eb
CANDSHA=1a9464558a7400ad66ee747a0623513ee303db11
trap 'vph down --run-id "$RUN"' EXIT
vph up $D/rsh-dt.yaml --run-id "$RUN" || exit 1
vph setup $D/rsh-dt.yaml --run-id "$RUN" \
  --set build.variants.base.valkey.ref=$BASESHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$CANDSHA || exit 1
echo "SETUPDONE $(date -u +%H:%M)"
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
DT=sinter,sunion,smembers,lrange100,hgetall,lpush,hset
for V in base cand; do prof dt $V 20 $DT; done
for V in base cand; do prof cc $V 25 mix-p1,mix-p16; done
for V in base cand; do prof zl $V 20 zinter2,zunion2,zrange100; done
echo "PROFS-DONE $(date -u +%H:%M)"
for s in dt cc zl; do
  $BASE/kit/bin/ab.sh "$RUN" $D/rsh-$s.yaml ctx$s 3 > $D/ctx$s.files || echo "ab $s failed"
  for f in $(cat $D/ctx$s.files); do [ -f "$f" ] && cp "$f" "$D/$(basename "$(dirname "$f")").results.json"; done
  echo "AB-DONE $s $(date -u +%H:%M)"
done
vph collect --run-id "$RUN"
vph ls
echo ALLDONE
