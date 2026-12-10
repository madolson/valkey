#!/usr/bin/env bash
# Driver for bucket-alloc-control-drift (row 92). Adapted from results/perf-bucket-alloc-unstable/run.sh:
# no gate; up, setup, discarded warm-up round zsord-w, 10 pre-registered A/B rounds (ab.sh), then a profile
# bench (base and cand, 60 s per workload): gatestat.sh (perf stat madvise/page faults, 10 s at 12-22 s) on
# zrange100, smembers, zrange100-post, smembers-post, srvperf.sh (22 s at 28-50 s) on zrange100 and
# zrange100-post. Collect, down.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 ROUNDS=10
D=/home/matolson/perf-valkey/wt/bucket-alloc-control-drift/results/perf-bucket-alloc-control-drift
export STAGE=perf-bucket-alloc-control-drift
BASESHA=e0f56bca209b86899bb434ba7bdc18821fd050eb
CANDSHA=8165e4a084ab57bf9b11fc983fd7bb02c26bbd3a
SPEC=$D/pv-zsord.yaml
trap 'vph down --run-id "$RUN"' EXIT
vph up $SPEC --run-id "$RUN" || exit 1
vph setup $SPEC --run-id "$RUN" \
  --set build.variants.base.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.base.valkey.ref=$BASESHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$CANDSHA || exit 1
echo SETUPDONE
vph run $SPEC --run-id "$RUN" --bench-id zsord-w --set 'benchmark.variants=[base,cand]'
cp ~/.vph/runs/$RUN/results/zsord-w/results.json $D/zsord-w.results.json 2>/dev/null
echo WARMUP-DONE
$BASE/kit/bin/ab.sh "$RUN" $SPEC zsord $ROUNDS > $D/zsord.files
for f in $(cat $D/zsord.files); do cp "$f" "$D/$(basename "$(dirname "$f")").results.json"; done
echo ABDONE
bench=prof log=$D/prof.log
vph run $SPEC --run-id "$RUN" --bench-id "$bench" --set 'benchmark.variants=[base,cand]' --set benchmark.duration_s=60 > "$log" 2>&1 &
vp=$!
for V in base cand; do
  for w in zrange100 smembers zrange100-post smembers-post; do
    until grep -q "$V/$w (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
    ($D/gatestat.sh "$RUN" "$bench-$V-$w" 10 12 > /dev/null || echo "gatestat $V $w failed") &
    case $w in zrange100*) ($BASE/kit/bin/srvperf.sh "$RUN" "$bench-$V-$w" 22 28 > /dev/null || echo "srvperf $V $w failed") & ;; esac
  done
done
wait $vp
wait
cp ~/.vph/runs/$RUN/results/$bench/results.json $D/$bench.results.json 2>/dev/null
echo PROFDONE
vph collect --run-id "$RUN"
echo ALLDONE
