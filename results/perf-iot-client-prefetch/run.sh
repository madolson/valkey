#!/usr/bin/env bash
# run.sh RUN: perf-iot-client-prefetch EC2 A/B. Base c436cab4, cand madolson/valkey perf-iot-client-prefetch.
# cciot r1-5 (mix-p1, mix-p16, mix-p16-2x), cc control r1-5 (mix-p1), cciotb r1-5 (mix-p1, mix-p16),
# then profile base and cand on iot-mix-p16 (60 s, srvperf 30 s from 20 s in).
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1
D=/home/matolson/perf-valkey/wt/iot-client-prefetch/results/perf-iot-client-prefetch
OUT=$D/$RUN; mkdir -p "$OUT"
BASESHA=c436cab4af62d73be3b8ff4ddf8e13ca08a65788
trap 'vph down --run-id "$RUN"' EXIT
vph up $BASE/docs/specs/pv-cc-iot.yaml --run-id "$RUN" || exit 1
vph setup $BASE/docs/specs/pv-cc-iot.yaml --run-id "$RUN" \
  --set build.variants.base.valkey.ref=$BASESHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=perf-iot-client-prefetch || exit 1
ab() { # spec bench rounds
  $BASE/kit/bin/ab.sh "$RUN" "$1" "$2" "$3" > "$OUT/$2.files" || echo "ab $2 failed"
  for f in $(cat "$OUT/$2.files"); do [ -f "$f" ] && cp "$f" "$OUT/$(basename "$(dirname "$f")").results.json"; done
}
ab $BASE/docs/specs/pv-cc-iot.yaml cciot 5
ab $D/pv-cc-p1.yaml cc 5
ab $D/pv-cc-iot-targets.yaml cciotb 5
for v in cand base; do
  bench=prof-$v; log=$OUT/$bench.log
  vph run $D/pv-cc-iot-prof.yaml --run-id "$RUN" --bench-id "$bench" --set "benchmark.variants=[$v]" \
    --set benchmark.duration_s=60 > "$log" 2>&1 &
  vp=$!
  until grep -q "$v/mix-p16 (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
  STAGE=perf-iot-client-prefetch $BASE/kit/bin/srvperf.sh "$RUN" "$bench-mix-p16" 30 20 || echo "srvperf $v failed"
  wait $vp
  f=$HOME/.vph/runs/$RUN/results/$bench/results.json; [ -f "$f" ] && cp "$f" "$OUT/$bench.results.json"
done
vph ls
echo RUN-DONE
