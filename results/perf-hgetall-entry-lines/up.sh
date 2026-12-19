#!/usr/bin/env bash
# Driver: up, setup, wait for local Tcl tests to pass (flag file), 5 A/B rounds. Downs only on failure.
set -euo pipefail
. ~/perf-valkey/kit/env.sh
RUN=pv-hel-1209-1054
D=/home/matolson/perf-valkey/results/perf-hgetall-entry-lines
trap 'rc=$?; [ $rc -ne 0 ] && vph down --run-id "$RUN"; exit $rc' EXIT
vph up $D/pv-dt-hel.yaml --run-id "$RUN"
vph setup $D/pv-dt-hel.yaml --run-id "$RUN" \
  --set build.variants.base.valkey.ref=c436cab4af62d73be3b8ff4ddf8e13ca08a65788 \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=6504a1edc884599e73bf29799c6bccd0bd9cfb3f
echo SETUPDONE
while [ ! -f $D/tests-ok ]; do [ -f $D/tests-bad ] && exit 1; sleep 20; done
~/perf-valkey/kit/bin/ab.sh "$RUN" $D/pv-dt-hel.yaml hel 5 > $D/hel.files
vph collect --run-id "$RUN"
echo ABDONE
