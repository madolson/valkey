#!/usr/bin/env bash
# findbatch-prefetch: base vs cand on one host pair, 5 alternating rounds (bench ids fb-r1..r5).
# Then holds up to 60 min: $FLAG.more runs rounds 6-10, $FLAG.prof runs $FLAG.prof.sh,
# $FLAG.hold-done ends (vph down via trap).
set -uo pipefail
. ~/perf-valkey/kit/env.sh
RUN=$1; SPEC=~/perf-valkey/results/perf-findbatch-prefetch/pv-fb.yaml; FLAG=/tmp/$RUN
BASE_SHA=c436cab4af62d73be3b8ff4ddf8e13ca08a65788; CAND=57c847fb66a8acb8ec65f97cb2b593308c5c77be
trap 'vph down --run-id "$RUN"' EXIT
~/perf-valkey/kit/bin/budget.sh 6.48 || exit 3
vph up "$SPEC" --run-id "$RUN" || exit 1
vph setup "$SPEC" --run-id "$RUN" \
  --set build.variants.base.valkey.ref=$BASE_SHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$CAND || exit 1
~/perf-valkey/kit/bin/ab.sh "$RUN" "$SPEC" fb 5 > ~/perf-valkey/results/perf-findbatch-prefetch/ab.files
echo ROUNDS-DONE
for i in $(seq 1 360); do
  [ -e $FLAG.hold-done ] && break
  if [ -e $FLAG.more ]; then rm -f $FLAG.more
    for r in 6 7 8 9 10; do
      if [ $((r % 2)) = 1 ]; then order='[base,cand]'; else order='[cand,base]'; fi
      vph run "$SPEC" --run-id "$RUN" --bench-id "fb-r$r" --set "benchmark.variants=$order"
    done; echo MORE-DONE; fi
  if [ -e $FLAG.prof ]; then rm -f $FLAG.prof; bash $FLAG.prof.sh; echo PROF-DONE; fi
  sleep 10
done
echo END
