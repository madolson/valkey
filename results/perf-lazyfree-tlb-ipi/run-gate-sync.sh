#!/usr/bin/env bash
# run-gate-sync.sh RUN: the gate-sync half of run-gate.sh on the same, already set-up hosts
# (run-gate.sh passed `no` unquoted, vph read it as a YAML bool and the server refused to start).
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1
R=$BASE/results/perf-lazyfree-tlb-ipi; SPEC=$R/pv-lti-gate.yaml; OUT=$R/$RUN; mkdir -p "$OUT"
export STAGE=perf-lazyfree-tlb-ipi
trap 'vph down --run-id "$RUN"' EXIT
b=gate-sync2; log=$OUT/$b.log
vph run "$SPEC" --run-id "$RUN" --bench-id $b --set 'benchmark.server.config.lazyfree-lazy-user-del="no"' \
  --set 'benchmark.server.config.lazyfree-lazy-server-del="no"' > "$log" 2>&1 &
vp=$!
for w in set64k hdel1m hunlink1m; do
  until grep -q "base/$w (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
  kill -0 $vp 2>/dev/null || break
  ( $BASE/kit/bin/srvperf.sh "$RUN" "$b-$w" 30 20 || echo "srvperf $b $w failed" ) &
  sleep 30
done
wait
f=$HOME/.vph/runs/$RUN/results/$b/results.json; [ -f "$f" ] && cp "$f" "$OUT/$b.results.json"
vph ls
echo RUN-DONE
