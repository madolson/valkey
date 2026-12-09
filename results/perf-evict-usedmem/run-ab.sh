#!/usr/bin/env bash
# run-ab.sh RUN BASESHA CANDREF
# evict-usedmem A/B: pv-cc-iot (targets) w + 10 rounds, pv-cc mix-p1 (control) w + 5 rounds,
# then 60 s profiles of base and cand on iot-mix-p16 (srvperf 30 s from 20 s in).
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 SHA=$2 CREF=$3
S=$BASE/docs/specs; D=$BASE/results/perf-evict-usedmem; OUT=$D/$RUN; mkdir -p "$OUT"
export STAGE=perf-evict-usedmem
trap 'vph down --run-id "$RUN"' EXIT
vph up "$S/pv-cc-iot.yaml" --run-id "$RUN" || exit 1
vph setup "$S/pv-cc-iot.yaml" --run-id "$RUN" --set build.variants.base.valkey.ref=$SHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$CREF || exit 1
cp_files() { for f in $(cat "$1"); do [ -f "$f" ] && cp "$f" "$OUT/$(basename "$(dirname "$f")").results.json"; done; }
# discarded warm-up rounds (both variants), then judged rounds
vph run "$S/pv-cc-iot.yaml" --run-id "$RUN" --bench-id cciot-w --set 'benchmark.variants=[base,cand]' >&2 || echo "warm-up cciot failed"
$BASE/kit/bin/ab.sh "$RUN" "$S/pv-cc-iot.yaml" cciot 10 > "$OUT/cciot.files" || echo "ab cciot failed"
cp_files "$OUT/cciot.files"
vph run "$D/pv-cc-mixp1.yaml" --run-id "$RUN" --bench-id cc-w --set 'benchmark.variants=[cand,base]' >&2 || echo "warm-up cc failed"
$BASE/kit/bin/ab.sh "$RUN" "$D/pv-cc-mixp1.yaml" cc 5 > "$OUT/cc.files" || echo "ab cc failed"
cp_files "$OUT/cc.files"
echo AB-DONE
for v in cand base; do
  bench=prof-$v; log=$OUT/$bench.log
  vph run "$D/pv-cc-iot-p16.yaml" --run-id "$RUN" --bench-id "$bench" --set "benchmark.variants=[$v]" \
    --set benchmark.duration_s=60 > "$log" 2>&1 &
  vp=$!
  until grep -q "$v/mix-p16 (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
  ( $BASE/kit/bin/srvperf.sh "$RUN" "$bench-mix-p16" 30 20 || echo "srvperf $v failed" ) &
  wait
  f=$HOME/.vph/runs/$RUN/results/$bench/results.json; [ -f "$f" ] && cp "$f" "$OUT/$bench.results.json"
done
vph ls
echo RUN-DONE
