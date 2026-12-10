#!/usr/bin/env bash
# Desktop gate on unstable e0f56bca (no #282), base vs base+53ca2dcc: madvise calls and page faults per ZUNION/SUNIONSTORE, base vs cand. Quick check only.
set -u
D=$(pwd); WT=/home/matolson/perf-valkey/wt
BASEBIN=/tmp/bazp/unst-base; CANDBIN=/tmp/bazp/unst-cand
FILL=/home/matolson/perf-valkey/results/perf-zunion-hash-insert/fill_zr.py
for v in base cand; do
  [ $v = base ] && B=$BASEBIN P=23600 || B=$CANDBIN P=23601
  rm -rf $D/$v; mkdir -p $D/$v
  taskset -c 0-3 $B/valkey-server --port $P --dir $D/$v --save '' --appendonly no --io-threads 1 --maxmemory 24gb --loglevel warning --daemonize no > $D/$v/server.log 2>&1 &
  SP=$!; echo $SP > $D/$v/pid; sleep 1
  VPH_TOOLS="{\"valkey-benchmark\": \"$B/valkey-benchmark\"}" VPH_HOST=127.0.0.1 VPH_PORT=$P VPH_PASSWORD_FILE= python3 -I $FILL > $D/$v/fill.log 2>&1
  $B/valkey-cli -p $P info memory | grep -E '^(used_memory|used_memory_rss|allocator_allocated|allocator_resident):' > $D/$v/mem.txt
  $B/valkey-cli -p $P dbsize >> $D/$v/mem.txt
  for w in zunion2 sunionstore2; do
    if [ $w = zunion2 ]; then CMD="ZUNION 2 z:__rand_int__ z:__rand_int__"; R=10000; else CMD="SUNIONSTORE sdst 2 s:__rand_int__ s:__rand_int__"; R=4000; fi
    taskset -c 8-11 $B/valkey-benchmark -p $P -c 50 --threads 4 -P 1 -r $R -n 2000000 $CMD > $D/$v/$w.bench.txt 2>&1 &
    BP=$!; sleep 3
    sudo -n perf stat -e syscalls:sys_enter_madvise,page-faults,'probe_libc:*' -p $SP -- sleep 10 > $D/$v/$w.stat.txt 2>&1 || sudo -n perf stat -e syscalls:sys_enter_madvise,page-faults -p $SP -- sleep 10 > $D/$v/$w.stat.txt 2>&1
    C1=$($B/valkey-cli -p $P info commandstats | tr -d '\r' | grep -i "cmdstat_${w%2}:" ); echo "$C1" >> $D/$v/$w.stat.txt
    kill $BP; wait $BP 2>/dev/null
  done
  $B/valkey-cli -p $P shutdown nosave >/dev/null 2>&1; wait $SP
done
