#!/usr/bin/env bash
# run-gate.sh RUN: lazyfree-tlb-ipi profile gate. Base only (e0f56bca2). Bench gate (defaults: every
# lazyfree-lazy-* yes) and gate-sync (lazyfree-lazy-user-del no, lazyfree-lazy-server-del no);
# per workload 60 s, srvperf 30 s at +20 s.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1
R=$BASE/results/perf-lazyfree-tlb-ipi; SPEC=$R/pv-lti-gate.yaml; OUT=$R/$RUN; mkdir -p "$OUT"
export STAGE=perf-lazyfree-tlb-ipi
trap 'vph down --run-id "$RUN"' EXIT
vph up "$SPEC" --run-id "$RUN" || exit 1
vph setup "$SPEC" --run-id "$RUN" || exit 1
for b in gate gate-sync; do
  extra=()
  [ $b = gate-sync ] && extra=(--set benchmark.server.config.lazyfree-lazy-user-del=no --set benchmark.server.config.lazyfree-lazy-server-del=no)
  log=$OUT/$b.log
  vph run "$SPEC" --run-id "$RUN" --bench-id $b ${extra[@]+"${extra[@]}"} > "$log" 2>&1 &
  vp=$!
  for w in set64k hdel1m hunlink1m; do
    until grep -q "base/$w (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
    ( $BASE/kit/bin/srvperf.sh "$RUN" "$b-$w" 30 20 || echo "srvperf $b $w failed" ) &
    sleep 30
  done
  wait
  f=$HOME/.vph/runs/$RUN/results/$b/results.json; [ -f "$f" ] && cp "$f" "$OUT/$b.results.json"
done
vph ls
echo RUN-DONE
