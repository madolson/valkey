#!/usr/bin/env bash
# run-rt.sh RUN: pre-registered retest of setop-reply-sync-free (HYPOTHESES.md row 36).
# Fresh hosts, same spec and fill as pv-srsf-1209-1106. One discarded warm-up round (w-r1),
# then 10 alternating rounds rt-r1..10. No profile, no extension. vph down via trap.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1; D=$BASE/results/perf-srsf-retest; SPEC=$D/pv-srsf.yaml
OUT=$D/$RUN; mkdir -p "$OUT"
BASESHA=c436cab4af62d73be3b8ff4ddf8e13ca08a65788; CAND=89a1975ac593a29e2a6fa0d0d342dc6fffce467b
trap 'vph down --run-id "$RUN"' EXIT
$BASE/kit/bin/budget.sh 6.48 || exit 3
vph up "$SPEC" --run-id "$RUN" || exit 1
vph setup "$SPEC" --run-id "$RUN" \
  --set build.variants.base.valkey.ref=$BASESHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$CAND || exit 1
$BASE/kit/bin/ab.sh "$RUN" "$SPEC" w 1 > "$OUT/w.files"
echo WARMUP-DONE
$BASE/kit/bin/ab.sh "$RUN" "$SPEC" rt 10 > "$OUT/rt.files"
for f in $(cat "$OUT/w.files" "$OUT/rt.files"); do b=$(basename $(dirname $f)); [ -f $f ] && cp $f "$OUT/$b.results.json"; done
echo ROUNDS-DONE
vph ls
echo END
