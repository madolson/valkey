#!/usr/bin/env bash
# run-srsf2.sh RUN: confirmatory A/B on the same (now warm) hosts after run-srsf.sh, bench srsf2-r1..r5,
# judged on its own. Decided after srsf-r1..r5 showed a host warm-up across rounds 1-2 (all
# workloads, controls too, ~+13% by round 3). Not an extension: no pooling with srsf-r*.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1; D=$BASE/results/perf-setop-reply-sync-free; SPEC=$D/pv-srsf.yaml; OUT=$D/$RUN
trap 'vph down --run-id "$RUN"' EXIT
$BASE/kit/bin/ab.sh "$RUN" "$SPEC" srsf2 5 > "$OUT/ab2.files"
for f in $(cat "$OUT/ab2.files"); do b=$(basename $(dirname $f)); [ -f $f ] && cp $f "$OUT/$b.results.json"; done
echo ROUNDS2-DONE
vph ls
echo END
