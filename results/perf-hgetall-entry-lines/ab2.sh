#!/usr/bin/env bash
set -euo pipefail
. ~/perf-valkey/kit/env.sh
RUN=pv-hel-1209-1054; D=/home/matolson/perf-valkey/results/perf-hgetall-entry-lines; S=$D/pv-dt-hel2.yaml
vph setup $S --run-id "$RUN" \
  --set build.variants.base.valkey.ref=c436cab4af62d73be3b8ff4ddf8e13ca08a65788 \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=6504a1edc884599e73bf29799c6bccd0bd9cfb3f
echo SETUP2DONE
while [ ! -f $D/tests2-ok ]; do [ -f $D/tests-bad ] && exit 1; sleep 20; done
for r in 1 2 3 4 5; do
  if [ $((r % 2)) = 1 ]; then order='[base,cand2]'; else order='[cand2,base]'; fi
  vph run $S --run-id "$RUN" --bench-id "hel2-r$r" --set "benchmark.variants=$order"
done
for r in 1 2 3 4 5; do echo "$HOME/.vph/runs/$RUN/results/hel2-r$r/results.json"; done > $D/hel2.files
vph collect --run-id "$RUN"
echo AB2DONE
