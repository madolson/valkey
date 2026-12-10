#!/usr/bin/env bash
# Driver: up, setup, wait for local Tcl tests (flag file), warm-up round (discarded, all three variants),
# 10 rounds of base/cand/cand32 in a balanced rotation, hgetall profiles of base, cand, cand32, collect, down.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
D=/home/matolson/perf-valkey/results/perf-hgetall-double-buffer; S=$D/pv-dt-hdb.yaml
RUN=$(cat $D/RUN)
export STAGE=perf-hgetall-double-buffer
trap 'vph down --run-id "$RUN"' EXIT
vph up $S --run-id "$RUN" || exit 1
vph setup $S --run-id "$RUN" || exit 1
echo SETUPDONE
while [ ! -f $D/tests-ok ]; do [ -f $D/tests-bad ] && exit 1; sleep 20; done
# Six orders; every pair of variants runs first in exactly 3 of 6.
ORDERS=('[base,cand,cand32]' '[cand32,cand,base]' '[cand,cand32,base]' '[base,cand32,cand]' '[cand32,base,cand]' '[cand,base,cand32]')
vph run $S --run-id "$RUN" --bench-id hdb-w-r1 --set "benchmark.variants=${ORDERS[0]}" || exit 1
echo WARMDONE
: > $D/hdb.files
for r in $(seq 1 10); do
  vph run $S --run-id "$RUN" --bench-id hdb-r$r --set "benchmark.variants=${ORDERS[$(( (r-1) % 6 ))]}" || exit 1
  echo "$HOME/.vph/runs/$RUN/results/hdb-r$r/results.json" >> $D/hdb.files
  echo ROUND $r $(date -u +%H:%M)
done
echo ABDONE
for V in base cand cand32; do
  bench=prof-$V; log=$D/$bench.log
  vph run $D/pv-dt-hdb-prof.yaml --run-id "$RUN" --bench-id "$bench" --set "benchmark.variants=[$V]" --set benchmark.duration_s=60 > "$log" 2>&1 &
  vp=$!
  until grep -q "$V/hgetall (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
  $BASE/kit/bin/srvperf.sh "$RUN" "$bench-hgetall" 30 20 || echo "srvperf failed"
  wait
  echo PROF-DONE $V
done
vph collect --run-id "$RUN"
echo ALLDONE
