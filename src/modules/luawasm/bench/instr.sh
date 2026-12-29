#!/bin/bash
# User-space instructions and cycles the server spends per EVALSHA, native vs
# luawasm. Instruction counts barely move with other load on the box, so this
# is the most repeatable comparison on a shared desktop. Needs perf.
#
#   bench/instr.sh                 # from src/modules/luawasm, after make
set -euo pipefail

cd "$(dirname "$0")/../../../.."
CLI=./src/valkey-cli
BENCH=./src/valkey-benchmark
MODULE=$PWD/src/modules/luawasm/libvalkeyluawasm.so
PORT=${PORT:-7813}

WORKLOADS=(
    "a_return1|200000|return 1|0"
    "b_get|200000|return server.call('GET', KEYS[1])|1 bench:k"
    "b_set|200000|return server.call('SET', KEYS[1], ARGV[1])|1 bench:k v"
    "c_100calls|10000|local r; for i = 1, 100 do r = server.call('GET', KEYS[1]) end return r|1 bench:k"
    "d_cpu|500|local s = 0; for i = 1, 100000 do s = (s + i * 7) % 1000003 end return s|0"
    "e_10k_reply|1000|local t = {}; for i = 1, 10000 do t[i] = i end return t|0"
)

echo "engine,workload,instructions_per_call,cycles_per_call"
for engine in native wasm; do
    extra=()
    [ $engine = wasm ] && extra=(--loadmodule "$MODULE" ${WASM_ARGS:-})
    ./src/valkey-server --port "$PORT" --save '' --appendonly no --logfile /tmp/luawasm-instr-$PORT.log \
        ${extra[@]+"${extra[@]}"} &
    pid=$!
    until $CLI -p "$PORT" ping >/dev/null 2>&1; do sleep 0.01; done
    for w in "${WORKLOADS[@]}"; do
        IFS='|' read -r name n script args <<<"$w"
        $CLI -p "$PORT" set bench:k 12345 >/dev/null
        sha=$($CLI -p "$PORT" script load "$script")
        # shellcheck disable=SC2086
        $BENCH -p "$PORT" -c 50 -n $((n / 10)) evalsha "$sha" $args >/dev/null # warm up
        perf stat -x, -e instructions:u,cycles:u -p "$pid" -o /tmp/luawasm-instr-$PORT.perf &
        perf_pid=$!
        sleep 0.2
        # shellcheck disable=SC2086
        $BENCH -p "$PORT" -c 50 -n "$n" evalsha "$sha" $args >/dev/null
        kill -INT $perf_pid
        wait $perf_pid || true
        ins=$(awk -F, '/instructions/ {print $1}' /tmp/luawasm-instr-$PORT.perf)
        cyc=$(awk -F, '/cycles/ {print $1}' /tmp/luawasm-instr-$PORT.perf)
        echo "$engine,$name,$((ins / n)),$((cyc / n))"
    done
    $CLI -p "$PORT" shutdown nosave >/dev/null 2>&1 || true
    wait $pid || true
done
