#!/bin/bash
# gate.sh VARIANT WORKLOAD...: desktop quick check, perf profile of the server under each workload.
V=$1; shift; P=23190; cd /tmp/ibpd-gate
taskset -c 20-23 ./$V-server --port $P --save '' --appendonly no --io-threads 1 --daemonize no --logfile $V.log & SP=$!
sleep 1; python3 fill_sets.py | ./valkey-cli -p $P --pipe > /dev/null; ./valkey-cli -p $P dbsize
for W in "$@"; do
  case $W in smembers) CMD="SMEMBERS s:__rand_int__";; sinter) CMD="SINTER s:__rand_int__ s:__rand_int__";; esac
  taskset -c 24-31 ./valkey-benchmark -p $P -c 50 --threads 4 -P 1 -r 4000 -n 100000000 -q $CMD > $V-$W.bench 2>&1 & BP=$!
  sleep 8; perf record -F 2000 -g -p $SP -o $V-$W.data -- sleep 15 2>/dev/null
  perf stat -e cycles,instructions -p $SP -- sleep 5 2> $V-$W.stat
  kill $BP; wait $BP 2>/dev/null
  perf report -i $V-$W.data --no-children --stdio --sort symbol 2>/dev/null | grep -E '^ +[0-9]' | head -12 > $V-$W.top
done
kill $SP; wait $SP
