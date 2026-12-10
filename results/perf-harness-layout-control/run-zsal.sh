#!/usr/bin/env bash
# Driver pv-zsal (row 53 retest, both variants aligned): up, setup, warm-up zsal-w (discarded),
# 10 rounds via ab.sh, collect, down. No profile: row 53 already has profiles.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1
D=/home/matolson/perf-valkey/wt/harness-layout-control/results/perf-harness-layout-control
trap 'vph down --run-id "$RUN"' EXIT
vph up $D/pv-zsal.yaml --run-id "$RUN" || exit 1
vph setup $D/pv-zsal.yaml --run-id "$RUN" || exit 1
echo SETUPDONE
vph run $D/pv-zsal.yaml --run-id "$RUN" --bench-id zsal-w --set 'benchmark.variants=[base,cand]'
cp ~/.vph/runs/$RUN/results/zsal-w/results.json $D/zsal-w.results.json
echo WARMUP-DONE
$BASE/kit/bin/ab.sh "$RUN" $D/pv-zsal.yaml zsal 10 > $D/zsal.files.vph
for f in $(cat $D/zsal.files.vph); do cp "$f" "$D/$(basename "$(dirname "$f")").results.json"; done
for r in $(seq 1 10); do echo $D/zsal-r$r.results.json; done > $D/zsal.files
vph collect --run-id "$RUN"
echo ALLDONE
