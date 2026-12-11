#!/usr/bin/env bash
# Driver for bacd-fill (row 93). Adapted from ../run.sh: up, setup, discarded warm-up round zfill-w,
# 10 pre-registered A/B rounds (ab.sh), collect, down. No profile bench (ttl 2.5 h; row 92 already
# profiled the fill case).
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 ROUNDS=10
D=/home/matolson/perf-valkey/wt/bucket-alloc-control-drift/results/perf-bucket-alloc-control-drift/fill
export STAGE=perf-bucket-alloc-control-drift
BASESHA=e0f56bca209b86899bb434ba7bdc18821fd050eb
CANDSHA=8165e4a084ab57bf9b11fc983fd7bb02c26bbd3a
SPEC=$D/pv-zfill.yaml
trap 'vph down --run-id "$RUN"' EXIT
vph up $SPEC --run-id "$RUN" || exit 1
vph setup $SPEC --run-id "$RUN" \
  --set build.variants.base.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.base.valkey.ref=$BASESHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$CANDSHA || exit 1
echo SETUPDONE
vph run $SPEC --run-id "$RUN" --bench-id zfill-w --set 'benchmark.variants=[base,cand]'
cp ~/.vph/runs/$RUN/results/zfill-w/results.json $D/zfill-w.results.json 2>/dev/null
echo WARMUP-DONE
$BASE/kit/bin/ab.sh "$RUN" $SPEC zfill $ROUNDS > $D/zfill.files
for f in $(cat $D/zfill.files); do cp "$f" "$D/$(basename "$(dirname "$f")").results.json"; done
echo ABDONE
vph collect --run-id "$RUN"
echo ALLDONE
