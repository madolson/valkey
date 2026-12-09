#!/usr/bin/env bash
# findbatch-prefetch fb3: base, cand=v2, cand2=v3 on one new host pair, 5 rounds (fb3-r1..r5),
# order base,cand,cand2 on odd rounds and reversed on even. vph down via trap at the end.
set -uo pipefail
. ~/perf-valkey/kit/env.sh
RUN=$1; D=~/perf-valkey/results/perf-findbatch-prefetch; SPEC=$D/pv-fb3.yaml
BASE_SHA=c436cab4af62d73be3b8ff4ddf8e13ca08a65788; V2=57c847fb66a8acb8ec65f97cb2b593308c5c77be; V3=cae67ca3fb27516b54bf350b351956fa446bb75e
trap 'vph down --run-id "$RUN"' EXIT
~/perf-valkey/kit/bin/budget.sh 6.48 || exit 3
vph up "$SPEC" --run-id "$RUN" || exit 1
vph setup "$SPEC" --run-id "$RUN" \
  --set build.variants.base.valkey.ref=$BASE_SHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$V2 \
  --set build.variants.cand2.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand2.valkey.ref=$V3 || exit 1
: > $D/ab3.files
for r in 1 2 3 4 5; do
  if [ $((r % 2)) = 1 ]; then order='[base,cand,cand2]'; else order='[cand2,cand,base]'; fi
  vph run "$SPEC" --run-id "$RUN" --bench-id "fb3-r$r" --set "benchmark.variants=$order"
  echo "$HOME/.vph/runs/$RUN/results/fb3-r$r/results.json" >> $D/ab3.files
done
echo ROUNDS-DONE
