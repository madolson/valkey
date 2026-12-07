#!/usr/bin/env bash
# Reproduce defrag latency-limit failures under runner-like stalls, interleaving several builds.
#
# usage: repro.sh [-n iters] [-t test] [-c cpus] [-m sigstop|oversub] [-s "smin smax gmin gmax"]
#                 [-l load_tree] [-p baseport] label=tree [label=tree ...]
#
#   -m sigstop  run stall.py against the tree's servers (default)
#   -m oversub  run `./runtest --clients 16` in load_tree on the same cpus, in a loop
#   -m bench    run -k valkey-server/valkey-benchmark pairs from load_tree on the same cpus
#
# Each tree must already be built. Prints one line per run: iter label PASS|FAIL max_latency_ms.
set -u
iters=40 pairs=4 cpus=0-3 mode=sigstop stall="4 6 100 300" load_tree= baseport=24000
test='Active Defrag tracking table: standalone'
while getopts n:t:c:m:s:l:p:k: o; do
    case $o in
    n) iters=$OPTARG ;; t) test=$OPTARG ;; c) cpus=$OPTARG ;; m) mode=$OPTARG ;;
    s) stall=$OPTARG ;; k) pairs=$OPTARG ;; l) load_tree=$OPTARG ;; p) baseport=$OPTARG ;; *) exit 2 ;;
    esac
done
shift $((OPTIND - 1))
here=$(cd "$(dirname "$0")" && pwd)
logdir=${LOGDIR:-/tmp/repro-defrag-latency.$$}
mkdir -p "$logdir"
echo "# logs in $logdir; mode=$mode cpus=$cpus stall=($stall) test='$test'" >&2

load_pid=
cleanup() {
    [ -n "$load_pid" ] && kill -- -"$load_pid" 2>/dev/null
    [ "$mode" = bench ] && pkill -f "^$load_tree/src/valkey-(server|benchmark)"
}
trap cleanup EXIT
if [ "$mode" = oversub ]; then
    [ -n "$load_tree" ] || { echo "-m oversub needs -l load_tree" >&2; exit 2; }
    setsid bash -c "cd '$load_tree' && while :; do taskset -c $cpus ./runtest --clients 16 \
        --baseport $((baseport + 5000)) --tags -slow >/dev/null 2>&1; done" &
    load_pid=$!
    sleep 30 # let the load ramp up
elif [ "$mode" = bench ]; then
    [ -n "$load_tree" ] || { echo "-m bench needs -l load_tree" >&2; exit 2; }
    setsid bash -c "
        for ((j = 0; j < $pairs; j++)); do
            p=\$(($baseport + 6000 + j))
            taskset -c $cpus '$load_tree/src/valkey-server' --port \$p --bind 127.0.0.1 --save '' --appendonly no \
                --dir /tmp >/dev/null 2>&1 &
            sleep 0.5
            taskset -c $cpus '$load_tree/src/valkey-benchmark' -p \$p -c 32 -n 2000000000 -r 100000 \
                -t set,get -l -q >/dev/null 2>&1 &
        done
        wait" &
    load_pid=$!
    sleep 5
fi

arms=("$@")
for ((i = 1; i <= iters; i++)); do
    # Rotate the arm order every iteration so no arm always runs first.
    for ((k = 0; k < ${#arms[@]}; k++)); do
        arm=${arms[$(((k + i) % ${#arms[@]}))]}
        label=${arm%%=*} tree=${arm#*=}
        log=$logdir/$label.$i.log
        stall_pid=
        if [ "$mode" = sigstop ]; then
            taskset -c "$cpus" python3 "$here/stall.py" "$tree" $stall &
            stall_pid=$!
        fi
        (cd "$tree" && taskset -c "$cpus" ./runtest --single tests/unit/memefficiency.tcl \
            --only "$test" --verbose --baseport "$baseport" >"$log" 2>&1)
        [ -n "$stall_pid" ] && kill "$stall_pid" 2>/dev/null && wait "$stall_pid" 2>/dev/null
        max=$(grep -o 'Validating max latency ([0-9]*)' "$log" | grep -o '[0-9]*' | sort -n | tail -1)
        if grep -q 'All tests passed' "$log"; then res=PASS; else res=FAIL; fi
        echo "$i $label $res ${max:--}"
    done
done
