#!/usr/bin/env bash
# setop-batch-lookup: 3-variant A/B (base, cand=v1, cand2=v2) on one host pair, 5 alternating rounds.
# After the rounds, waits up to 40 min for $FLAG.hold-done (or $FLAG.prof to run a profile bench) before vph down.
set -uo pipefail
. ~/perf-valkey/kit/env.sh
RUN=$1; SPEC=~/perf-valkey/docs/specs/pv-dt-setop.yaml; FLAG=/tmp/$RUN
BASE_SHA=c436cab4af62d73be3b8ff4ddf8e13ca08a65788; V1=7a973a5a3; V2=1c295548c234b3df15ea2ef88ea7978db1a85703
trap 'vph down --run-id "$RUN"' EXIT
~/perf-valkey/kit/bin/budget.sh 6.48 || exit 3
vph up "$SPEC" --run-id "$RUN" || exit 1
V1=$(git -C ~/perf-valkey/repo rev-parse $V1)
vph setup "$SPEC" --run-id "$RUN" \
  --set build.variants.base.valkey.ref=$BASE_SHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$V1 \
  --set build.variants.cand2.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand2.valkey.ref=$V2 || exit 1
for r in 1 2 3 4 5; do
  if [ $((r % 2)) = 1 ]; then order='[base,cand,cand2]'; else order='[cand2,cand,base]'; fi
  vph run "$SPEC" --run-id "$RUN" --bench-id "ab-r$r" --set "benchmark.variants=$order"
done
echo ROUNDS-DONE
for i in $(seq 1 240); do
  [ -e $FLAG.hold-done ] && break
  if [ -e $FLAG.prof ]; then rm -f $FLAG.prof; bash $FLAG.prof.sh; fi
  sleep 10
done
echo END
