#!/usr/bin/env bash
# Driver: up, setup, wait for local Tcl tests (flag file), warm-up round (discarded), 10 A/B rounds,
# hgetall profiles of base and cand, collect, down.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$(cat /home/matolson/perf-valkey/results/perf-hgetall-pipelined-batches/RUN)
D=/home/matolson/perf-valkey/results/perf-hgetall-pipelined-batches; S=$D/pv-dt-hpb.yaml
export STAGE=perf-hgetall-pipelined-batches
trap 'vph down --run-id "$RUN"' EXIT
vph up $S --run-id "$RUN" || exit 1
vph setup $S --run-id "$RUN" || exit 1
echo SETUPDONE
while [ ! -f $D/tests-ok ]; do [ -f $D/tests-bad ] && exit 1; sleep 20; done
~/perf-valkey/kit/bin/ab.sh "$RUN" $S hpb-w 1 > /dev/null || exit 1
echo WARMDONE
~/perf-valkey/kit/bin/ab.sh "$RUN" $S hpb 10 > $D/hpb.files || exit 1
echo ABDONE
for V in base cand; do
  bench=prof-$V; log=$D/$bench.log
  vph run $D/pv-dt-hpb-prof.yaml --run-id "$RUN" --bench-id "$bench" --set "benchmark.variants=[$V]" --set benchmark.duration_s=60 > "$log" 2>&1 &
  vp=$!
  until grep -q "$V/hgetall (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
  $BASE/kit/bin/srvperf.sh "$RUN" "$bench-hgetall" 30 20 || echo "srvperf failed"
  wait
  echo PROF-DONE $V
done
vph collect --run-id "$RUN"
echo ALLDONE
