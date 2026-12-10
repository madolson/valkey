#!/usr/bin/env bash
# Driver: up, setup, gate bench (base and cand, 60 s per workload: perf stat madvise/page faults
# 12-22 s in, profile 28-50 s in), stop if cand does not cut zunion2 madvise calls by half,
# discarded warm-up round zs-w, 10 A/B rounds, collect, down. Copy of results/perf-bucket-alloc-no-zero-purge/run.sh with base/cand/paths changed.
# results/perf-zunion-hash-insert/run.sh.
set -uo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=$1 CANDSHA=$2 ROUNDS=10
D=/home/matolson/perf-valkey/wt/bucket-alloc-unstable/results/perf-bucket-alloc-unstable
export STAGE=perf-bucket-alloc-unstable
BASESHA=e0f56bca209b86899bb434ba7bdc18821fd050eb
PD=$BASE/results/$STAGE/perf/$RUN
trap 'vph down --run-id "$RUN"' EXIT
vph up $D/pv-zs.yaml --run-id "$RUN" || exit 1
vph setup $D/pv-zs.yaml --run-id "$RUN" \
  --set build.variants.base.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.base.valkey.ref=$BASESHA \
  --set build.variants.cand.valkey.repo=https://github.com/madolson/valkey.git \
  --set build.variants.cand.valkey.ref=$CANDSHA || exit 1
echo SETUPDONE
bench=gate log=$D/gate.log
vph run $D/pv-zs-gate.yaml --run-id "$RUN" --bench-id "$bench" --set 'benchmark.variants=[base,cand]' --set benchmark.duration_s=60 > "$log" 2>&1 &
vp=$!
for V in base cand; do
  for w in zunion2 zunionstore2 sunionstore2; do
    until grep -q "$V/$w (run)" "$log" || ! kill -0 $vp 2>/dev/null; do sleep 2; done
    ($D/gatestat.sh "$RUN" "$bench-$V-$w" 10 12 > /dev/null || echo "gatestat $V $w failed") &
    ($BASE/kit/bin/srvperf.sh "$RUN" "$bench-$V-$w" 22 28 > /dev/null || echo "srvperf $V $w failed") &
  done
done
wait
cp ~/.vph/runs/$RUN/results/$bench/results.json $D/$bench.results.json 2>/dev/null
grep -H madvise $PD/gate-*.gstat.txt
b=$(awk '/madvise/ {gsub(",","",$1); print $1}' $PD/gate-base-zunion2.gstat.txt)
c=$(awk '/madvise/ {gsub(",","",$1); print $1}' $PD/gate-cand-zunion2.gstat.txt)
echo "GATE zunion2 madvise base=$b cand=$c"
if [ -z "$b" ] || [ -z "$c" ] || [ $((c * 2)) -ge "$b" ]; then echo GATEFAIL; exit 2; fi
echo GATEPASS
vph run $D/pv-zs.yaml --run-id "$RUN" --bench-id zs-w --set 'benchmark.variants=[base,cand]'
cp ~/.vph/runs/$RUN/results/zs-w/results.json $D/zs-w.results.json 2>/dev/null
echo WARMUP-DONE
$BASE/kit/bin/ab.sh "$RUN" $D/pv-zs.yaml zs $ROUNDS > $D/zs.files
for f in $(cat $D/zs.files); do cp "$f" "$D/$(basename "$(dirname "$f")").results.json"; done
echo ABDONE
vph collect --run-id "$RUN"
echo ALLDONE
