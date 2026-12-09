#!/usr/bin/env bash
# driver37.sh RUN BASESHA CANDSHA: row 37. base = #273 head, cand = perf-mainthread-batch-pipelined.
# Spec pv-cc-p.yaml (pv-cc minus big-4k). Warm-up bench pl-w (both variants, discarded), then
# 10 alternating rounds pl-r1..10 (planned up front: expected win small, under mix-p16's ~2% MDE).
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 BSHA=$2 CSHA=$3
OUT=$BASE/results/perf-mainthread-batch-pipelined; S=$OUT/pv-cc-p.yaml; cd "$OUT"
trap 'vph down --run-id "$RUN"' EXIT
vph up "$S" --run-id "$RUN" || exit 1
vph setup "$S" --run-id "$RUN" \
  --set build.variants.base.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.base.valkey.ref=$BSHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$CSHA || exit 1
vph run "$S" --run-id "$RUN" --bench-id pl-w --set 'benchmark.variants=[base,cand]' || echo "warm-up failed"
$BASE/kit/bin/ab.sh "$RUN" "$S" pl 10 > "$OUT/pl.files" || echo "ab pl failed"
for f in $(cat "$OUT/pl.files") $HOME/.vph/runs/$RUN/results/pl-w/results.json; do
  [ -f "$f" ] && cp "$f" "$OUT/$(basename "$(dirname "$f")").results.json"; done
echo AB-DONE; vph ls; echo DRIVER-DONE
