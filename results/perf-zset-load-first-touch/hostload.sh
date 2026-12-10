#!/bin/bash
# Runs on the vph server host as root (sent by ssmload.sh). Args: MODE FILLVARIANT LOADS VARIANTS...
#   MODE fill|nofill: fill a fresh server (FILLVARIANT build, gen_z.py) and SAVE to /tmp/zg/a/dump.rdb.
#   Then: if PROFILE=1, one perf-record'ed startup load and one perf-stat'ed load of VARIANTS[0];
#   then LOADS timed loads per variant, alternating order per round (odd: listed order, even: reversed).
# Every load: own port 7102, dir /tmp/zg/a, save '', appendonly no, taskset -c 0-7, until INFO
# persistence says loading:0. Output in /tmp/zg/out.
set -eu
MODE=$1 FILLV=$2 LOADS=$3; shift 3; VARS=("$@")
W=/tmp/zg; mkdir -p $W/a $W/out; cd $W
vdir() { python3 -c "import json;print(json.load(open('/opt/vph/variants/$1.json'))['valkey'])"; }
if pidof valkey-server; then echo "a valkey-server is already running; refusing" >&2; exit 2; fi
CLI=$(vdir $FILLV)/bin/valkey-cli
COMMON="--bind 127.0.0.1 --dir $W/a --save '' --appendonly no --io-threads 1 --maxmemory 24gb --maxmemory-policy noeviction --protected-mode yes"
if [ "$MODE" = fill ]; then
  rm -f $W/a/dump.rdb
  eval $(vdir $FILLV)/bin/valkey-server --port 7101 $COMMON --daemonize yes --logfile $W/out/fill.log
  until $CLI -p 7101 PING 2>/dev/null | grep -q PONG; do sleep 0.2; done
  t0=$(date +%s); python3 $W/gen_z.py | $CLI -p 7101 --pipe > $W/out/fill.out; echo "fill $(( $(date +%s)-t0 )) s" >> $W/out/fill.out
  $CLI -p 7101 DBSIZE >> $W/out/fill.out
  $CLI -p 7101 OBJECT ENCODING z:000000000000 >> $W/out/fill.out
  $CLI -p 7101 INFO memory | grep -E '^used_memory(_rss)?:' >> $W/out/fill.out
  $CLI -p 7101 SAVE >> $W/out/fill.out
  $CLI -p 7101 SHUTDOWN NOSAVE || true
  while pidof valkey-server >/dev/null; do sleep 0.2; done
  ls -l $W/a/dump.rdb >> $W/out/fill.out
fi
waitload() {  # waitload PID: until loading:0, then shutdown; prints wall seconds from start
  until $CLI -p 7102 INFO persistence 2>/dev/null | grep -q '^loading:0'; do sleep 0.02; done
  $CLI -p 7102 DBSIZE > $W/out/last.dbsize
  $CLI -p 7102 SHUTDOWN NOSAVE >/dev/null 2>&1 || true
  wait $1 || true
}
loadone() {  # loadone VARIANT TAG [wrapper...]
  local v=$1 tag=$2; shift 2
  local log=$W/out/load-$tag.log; rm -f $log
  eval "$@" taskset -c 0-7 $(vdir $v)/bin/valkey-server --port 7102 $COMMON --daemonize no --logfile $log &
  waitload $!
  local s; s=$(grep -o 'DB loaded from disk: [0-9.]* seconds' $log | grep -o '[0-9.]*' | head -1)
  echo "$tag $v $s $(cat $W/out/last.dbsize)" >> $W/out/loads.txt
}
if [ "${PROFILE:-0}" = 1 ]; then
  v=${VARS[0]}
  loadone $v prof-$v perf record -F 999 --call-graph dwarf -o $W/out/pv-$v.data --
  loadone $v stat-$v "perf stat -e cycles,instructions,branch-misses,page-faults -o $W/out/stat-$v.txt --"
  perf report -i $W/out/pv-$v.data --no-children --sort comm,dso,sym --stdio 2>/dev/null | grep -v '^$' | head -400 > $W/out/report-$v.txt
  perf script -i $W/out/pv-$v.data 2>/dev/null | gzip -1 > $W/out/script-$v.gz
  rm -f $W/out/pv-$v.data
fi
for r in $(seq 1 $LOADS); do
  if [ $((r % 2)) = 1 ]; then order=("${VARS[@]}"); else order=($(printf '%s\n' "${VARS[@]}" | tac)); fi
  for v in "${order[@]}"; do loadone $v r$r-$v; done
done
echo done
