#!/usr/bin/env bash
# prof.sh VARIANT: 60 s hgetall, srvperf 30 s from 20 s in.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=pv-hel-1209-1054 V=$1; D=/home/matolson/perf-valkey/results/perf-hgetall-entry-lines; export STAGE=perf-hgetall-entry-lines
bench=prof-$V; log=$D/$bench.log
vph run $D/pv-dt-hel-prof.yaml --run-id "$RUN" --bench-id "$bench" --set "benchmark.variants=[$V]" --set benchmark.duration_s=60 > "$log" 2>&1 &
vp=$!
until grep -q "$V/hgetall (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
$BASE/kit/bin/srvperf.sh "$RUN" "$bench-hgetall" 30 20 || echo "srvperf failed"
wait
echo PROF-DONE $V
