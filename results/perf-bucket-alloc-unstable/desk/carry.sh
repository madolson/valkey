#!/usr/bin/env bash
# Desktop quick check (not a decision): is the zrange100/smembers control gain carry-over from the
# union workloads earlier in the same server lifetime? Per variant: fresh server, fill, zrange100 +
# smembers (pre), sunionstore2 + zunion2 burst, zrange100 + smembers (post). Binaries: /tmp/bazp
# unst-base (e0f56bca) and unst-cand (e0f56bca + 53ca2dcc), built by the bucket-alloc-no-zero-purge agent.
set -u
D=$(pwd); FILL=/home/matolson/perf-valkey/results/perf-zunion-hash-insert/fill_zr.py
for v in $*; do
  B=/tmp/bazp/unst-$v; P=23210; O=$D/$v.$(date +%H%M%S); mkdir -p $O
  taskset -c 0-3 $B/valkey-server --port $P --dir $O --save '' --appendonly no --io-threads 1 --maxmemory 24gb --loglevel warning > $O/server.log 2>&1 &
  SP=$!; sleep 1
  VPH_TOOLS="{\"valkey-benchmark\": \"$B/valkey-benchmark\"}" VPH_HOST=127.0.0.1 VPH_PORT=$P VPH_PASSWORD_FILE= python3 -I $FILL > $O/fill.log 2>&1
  bm() { taskset -c 8-11 $B/valkey-benchmark -p $P -c 50 --threads 4 -P 1 -q "$@" 2>&1 | tr '\r' '\n' | grep 'requests per second' | tail -1; }
  for ph in pre burst post; do
    if [ $ph = burst ]; then
      echo "burst sunionstore2 $(bm -r 4000 -n 300000 SUNIONSTORE sdst 2 s:__rand_int__ s:__rand_int__)" >> $O/res.txt
      echo "burst zunion2 $(bm -r 10000 -n 200000 ZUNION 2 z:__rand_int__ z:__rand_int__)" >> $O/res.txt
    else
      echo "$ph zrange100 $(bm -r 10000 -n 2000000 ZRANGE z:__rand_int__ 0 99)" >> $O/res.txt
      echo "$ph smembers $(bm -r 4000 -n 600000 SMEMBERS s:__rand_int__)" >> $O/res.txt
    fi
  done
  $B/valkey-cli -p $P info memory | grep -E '^(used_memory|used_memory_rss|allocator_resident):' >> $O/res.txt
  $B/valkey-cli -p $P shutdown nosave >/dev/null 2>&1; wait $SP
  echo "== $v $O"; cat $O/res.txt
done
