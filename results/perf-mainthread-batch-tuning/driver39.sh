#!/usr/bin/env bash
# driver39.sh RUN SHA: row 39, prefetch-batch-max-size 16 (variant base) vs 32 (variant cand),
# both variants built from the same SHA (#273 head). Per round two `vph run`s, one variant each,
# the cand one with --set benchmark.server.config.prefetch-batch-max-size=32. Order alternates:
# odd rounds 16 then 32, even rounds 32 then 16. Warm-up round bt-w (discarded), then 10 rounds
# (planned up front: expected 0-4% < mix-p1 MDE ~4%). Then commands from ./next.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 SHA=$2
S=$BASE/docs/specs/pv-cc.yaml; OUT=$BASE/results/perf-mainthread-batch-tuning; cd "$OUT"
trap 'vph down --run-id "$RUN"' EXIT
vph up "$S" --run-id "$RUN" --set topology.ttl_hours=3.5 || exit 1
vph setup "$S" --run-id "$RUN" \
  --set build.variants.base.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.base.valkey.ref=$SHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$SHA || exit 1
one() { # bench variant
  if [ "$2" = cand ]; then x=(--set benchmark.server.config.prefetch-batch-max-size=32); else x=(); fi
  vph run "$S" --run-id "$RUN" --bench-id "$1" --set "benchmark.variants=[$2]" ${x[@]+"${x[@]}"} || echo "run $1 failed"
  f=$HOME/.vph/runs/$RUN/results/$1/results.json; [ -f "$f" ] && cp "$f" "$OUT/$1.results.json"; }
round() { # name order(odd|even)
  if [ "$2" = odd ]; then one "$1-16" base; one "$1-32" cand; else one "$1-32" cand; one "$1-16" base; fi
  echo "ROUND-DONE $1"; }
round bt-w odd
for r in $(seq 1 10); do round bt-r$r $([ $((r % 2)) = 1 ] && echo odd || echo even); done
for r in $(seq 1 10); do echo "$OUT/bt-r$r-16.results.json $OUT/bt-r$r-32.results.json"; done > bt.files
echo PHASE1-DONE
deadline=$(( $(date +%s) + 1200 ))
prof() { spec=$1 bench=$2 var=$3 wls=$4; log=$OUT/$bench.log; shift 4
  vph run "$BASE/docs/specs/$spec.yaml" --run-id "$RUN" --bench-id "$bench" --set "benchmark.variants=[$var]" \
    --set benchmark.duration_s=60 "$@" > "$log" 2>&1 & vp=$!
  for w in ${wls//,/ }; do
    until grep -q "$var/$w (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
    ( $BASE/kit/bin/srvperf.sh "$RUN" "$bench-$w" 30 20 || echo "srvperf $w failed" ) &
    sleep 30
  done; wait; echo "PROF-DONE $bench"; }
while [ "$(date +%s)" -lt "$deadline" ]; do
  if [ -s next ]; then cmd=$(head -1 next); sed -i 1d next; echo "CMD $cmd"
    set -- $cmd
    case $1 in prof) shift; prof "$@";; down) break;; esac
    deadline=$(( $(date +%s) + 1200 ))
  else sleep 10; fi
done
vph ls; echo DRIVER-DONE
