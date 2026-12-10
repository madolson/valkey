#!/usr/bin/env bash
# Driver pv-lc: up, setup (4 variants), warm-up round lc-w (discarded), 10 rounds lc-r1..r10.
# Odd rounds a,ap,b,bp; even rounds bp,b,ap,a: within-pair order and pair position both alternate.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1
D=/home/matolson/perf-valkey/wt/harness-layout-control/results/perf-harness-layout-control
trap 'vph down --run-id "$RUN"' EXIT
vph up $D/pv-lc.yaml --run-id "$RUN" || exit 1
vph setup $D/pv-lc.yaml --run-id "$RUN" || exit 1
echo SETUPDONE
vph run $D/pv-lc.yaml --run-id "$RUN" --bench-id lc-w --set 'benchmark.variants=[a,ap,b,bp]'
echo WARMUP-DONE
for r in $(seq 1 10); do
  if [ $((r % 2)) = 1 ]; then o='[a,ap,b,bp]'; else o='[bp,b,ap,a]'; fi
  vph run $D/pv-lc.yaml --run-id "$RUN" --bench-id lc-r$r --set "benchmark.variants=$o"
  cp ~/.vph/runs/$RUN/results/lc-r$r/results.json $D/lc-r$r.results.json
  echo ROUND-DONE $r
done
cp ~/.vph/runs/$RUN/results/lc-w/results.json $D/lc-w.results.json
for r in $(seq 1 10); do echo $D/lc-r$r.results.json; done > $D/lc.files
vph collect --run-id "$RUN"
echo ALLDONE
