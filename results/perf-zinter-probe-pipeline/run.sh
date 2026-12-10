#!/usr/bin/env bash
# Driver: run.sh RUN. up, setup (base #283 head, cand pipeline, candb batch 32), wait for local
# tests (tests-ok flag), discarded warm-up zpp-w, 10 rounds zpp-r1..r10 in a balanced rotation of
# the three variants (pre-registered, README.md), zinter2 profiles of base, cand, candb, collect, down.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1
D=/home/matolson/perf-valkey/results/perf-zinter-probe-pipeline; S=$D/pv-zpp.yaml
export STAGE=perf-zinter-probe-pipeline
BASESHA=1e1c39446b31d43099dd5817887fd133ffab970c
CANDSHA=7c8fcbd49f1e375fbfc6736ca66d207b1fe4b242
CANDBSHA=2705daf376918d92856d274ee6d9974416cf8c32
M=https://github.com/madolson/valkey.git
SETS=(--set build.variants.base.valkey.repo=$M --set build.variants.base.valkey.ref=$BASESHA
      --set build.variants.cand.valkey.repo=$M --set build.variants.cand.valkey.ref=$CANDSHA
      --set build.variants.candb.valkey.repo=$M --set build.variants.candb.valkey.ref=$CANDBSHA)
trap 'vph down --run-id "$RUN"' EXIT
vph up $S --run-id "$RUN" || exit 1
vph setup $S --run-id "$RUN" "${SETS[@]}" || exit 1
echo SETUPDONE $(date -u +%H:%M)
while [ ! -f $D/tests-ok ]; do [ -f $D/tests-bad ] && exit 1; sleep 20; done
# Six orders; every pair of variants runs first in exactly 3 of 6.
ORDERS=('[base,cand,candb]' '[candb,cand,base]' '[cand,candb,base]' '[base,candb,cand]' '[candb,base,cand]' '[cand,base,candb]')
vph run $S --run-id "$RUN" --bench-id zpp-w --set "benchmark.variants=${ORDERS[0]}" || exit 1
cp ~/.vph/runs/$RUN/results/zpp-w/results.json $D/zpp-w.results.json
echo WARMDONE $(date -u +%H:%M)
: > $D/zpp.files
for r in $(seq 1 10); do
  vph run $S --run-id "$RUN" --bench-id zpp-r$r --set "benchmark.variants=${ORDERS[$(( (r-1) % 6 ))]}" || exit 1
  f=$HOME/.vph/runs/$RUN/results/zpp-r$r/results.json
  echo "$f" >> $D/zpp.files; cp "$f" $D/zpp-r$r.results.json
  echo ROUND $r $(date -u +%H:%M)
done
echo ABDONE
for V in base cand candb; do
  bench=prof-$V; log=$D/$bench.log
  vph run $D/pv-zpp-prof.yaml --run-id "$RUN" --bench-id "$bench" --set "benchmark.variants=[$V]" --set benchmark.duration_s=60 > "$log" 2>&1 &
  vp=$!
  until grep -q "$V/zinter2 (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
  $BASE/kit/bin/srvperf.sh "$RUN" "$bench-zinter2" 30 20 || echo "srvperf failed $V"
  wait
  cp ~/.vph/runs/$RUN/results/$bench/results.json $D/$bench.results.json 2>/dev/null
  echo PROF-DONE $V $(date -u +%H:%M)
done
vph collect --run-id "$RUN"
echo ALLDONE $(date -u +%H:%M)
