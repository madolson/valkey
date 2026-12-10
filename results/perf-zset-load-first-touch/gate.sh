#!/usr/bin/env bash
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=pv-zlft-gate-1210-1401 D=/home/matolson/perf-valkey/results/perf-zset-load-first-touch
trap 'vph down --run-id "$RUN"' EXIT
vph up $D/pv-zg.yaml --run-id "$RUN" || exit 1
vph setup $D/pv-zg.yaml --run-id "$RUN" || exit 1
echo SETUPDONE
PROFILE=1 $D/ssmload.sh "$RUN" $D/gate fill base 3 base
echo GATEDONE
