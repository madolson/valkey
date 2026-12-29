#!/bin/bash
# Compare the native Lua engine with luawasm on the same valkey-server binary.
#
#   bench/bench.sh [reps]          # from src/modules/luawasm, after make
#
# Prints one CSV row per engine/workload/rep:
#   engine,workload,rps,p50_ms,p99_ms,usec_per_call,cpu_usec_per_call
# rps and latencies come from valkey-benchmark (50 clients). usec_per_call is
# the server's own EVALSHA time from INFO commandstats; cpu_usec_per_call is
# server CPU time (user+sys) per call. The last two are the least sensitive to
# other load on the box. Desktop numbers are only meaningful relative to each
# other.
set -euo pipefail

cd "$(dirname "$0")/../../../.."
REPS=${1:-3}
SERVER=./src/valkey-server
CLI=./src/valkey-cli
BENCH=./src/valkey-benchmark
MODULE=$PWD/src/modules/luawasm/libvalkeyluawasm.so
PORT=${PORT:-7811}
SERVER_CPU=${SERVER_CPU:-2}
CLIENT_CPUS=${CLIENT_CPUS:-8-11}

# name|requests|script|numkeys and args
WORKLOADS=(
    "a_return1|400000|return 1|0"
    "b_get|300000|return server.call('GET', KEYS[1])|1 bench:k"
    "b_set|300000|return server.call('SET', KEYS[1], ARGV[1])|1 bench:k v"
    "c_100calls|20000|local r; for i = 1, 100 do r = server.call('GET', KEYS[1]) end return r|1 bench:k"
    "d_cpu|2000|local s = 0; for i = 1, 100000 do s = (s + i * 7) % 1000003 end return s|0"
    "e_10k_reply|3000|local t = {}; for i = 1, 10000 do t[i] = i end return t|0"
)

start_server() {
    local extra=()
    [ "$1" = wasm ] && extra=(--loadmodule "$MODULE" ${WASM_ARGS:-})
    taskset -c "$SERVER_CPU" $SERVER --port "$PORT" --save '' --appendonly no --daemonize no \
        --logfile /tmp/luawasm-bench-$PORT.log ${extra[@]+"${extra[@]}"} &
    SERVER_PID=$!
    for _ in $(seq 100); do $CLI -p "$PORT" ping >/dev/null 2>&1 && return; sleep 0.05; done
    echo "server did not start" >&2
    exit 1
}

stop_server() {
    $CLI -p "$PORT" shutdown nosave >/dev/null 2>&1 || true
    wait "$SERVER_PID" 2>/dev/null || true
}

cpu_usec() {
    $CLI -p "$PORT" info cpu | tr -d '\r' |
        awk -F: '/^used_cpu_(user|sys):/ {s += $2} END {printf "%.0f", s * 1000000}'
}

run() { # engine rep
    for w in "${WORKLOADS[@]}"; do
        IFS='|' read -r name n script args <<<"$w"
        $CLI -p "$PORT" set bench:k 12345 >/dev/null
        sha=$($CLI -p "$PORT" script load "$script")
        $CLI -p "$PORT" config resetstat >/dev/null
        cpu0=$(cpu_usec)
        # shellcheck disable=SC2086
        line=$(taskset -c "$CLIENT_CPUS" $BENCH -p "$PORT" -c 50 -n "$n" --csv evalsha "$sha" $args | tail -1)
        cpu1=$(cpu_usec)
        IFS=',' read -r _ rps _ _ p50 _ p99 _ <<<"$(tr -d '"' <<<"$line")"
        upc=$($CLI -p "$PORT" info commandstats | tr -d '\r' |
            sed -n 's/^cmdstat_evalsha:.*usec_per_call=\([0-9.]*\).*/\1/p')
        echo "$1,$name,$rps,$p50,$p99,$upc,$(((cpu1 - cpu0) / n)),$2"
    done
}

echo "engine,workload,rps,p50_ms,p99_ms,usec_per_call,cpu_usec_per_call,rep"
for rep in $(seq "$REPS"); do
    for engine in native wasm; do
        start_server $engine
        run $engine "$rep"
        stop_server
    done
done
