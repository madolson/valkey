#!/usr/bin/env bash
# run-rest.sh RUN ABPID: takes over from run-ab.sh after its cciot rounds (driver SIGKILLed at
# 16:42 to reorder): wait for ab.sh ABPID, then profiles (cand, base) first, control second.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 ABPID=$2
D=$BASE/results/perf-evict-usedmem; OUT=$D/$RUN
export STAGE=perf-evict-usedmem
trap 'vph down --run-id "$RUN"' EXIT
while kill -0 $ABPID 2>/dev/null; do sleep 10; done
cp_files() { for f in $(cat "$1"); do [ -f "$f" ] && cp "$f" "$OUT/$(basename "$(dirname "$f")").results.json"; done; }
cp_files "$OUT/cciot.files"
echo CCIOT-DONE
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
echo PROF-DONE
vph run "$D/pv-cc-mixp1.yaml" --run-id "$RUN" --bench-id cc-w --set 'benchmark.variants=[cand,base]' >&2 || echo "warm-up cc failed"
$BASE/kit/bin/ab.sh "$RUN" "$D/pv-cc-mixp1.yaml" cc 5 > "$OUT/cc.files" || echo "ab cc failed"
cp_files "$OUT/cc.files"
echo AB-DONE
vph ls
echo RUN-DONE
