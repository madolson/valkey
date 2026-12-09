#!/usr/bin/env bash
# prof.sh RUN VARIANT: 60 s per workload of pv-dt-lvp-prof.yaml, srvperf 30 s from 20 s in.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 V=$2; D=/home/matolson/perf-valkey/results/perf-list-value-prefetch; export STAGE=perf-list-value-prefetch
bench=prof-$V; log=$D/$bench.log
vph run $D/pv-dt-lvp-prof.yaml --run-id "$RUN" --bench-id "$bench" --set "benchmark.variants=[$V]" --set benchmark.duration_s=60 > "$log" 2>&1 &
vp=$!
for w in lpush lrange100; do
  until grep -q "$V/$w (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
  ( $BASE/kit/bin/srvperf.sh "$RUN" "$bench-$w" 30 20 || echo "srvperf $w failed" ) &
  sleep 30
done
wait
echo PROF-DONE $V
