#!/bin/bash
# Startup, compile and memory costs of native Lua vs luawasm on one box.
#
#   bench/load.sh                  # from src/modules/luawasm, after make
#
# Per engine: server start-to-ready time, RSS and engine memory when idle,
# SCRIPT LOAD and FUNCTION LOAD cost (server usec_per_call), and the memory
# held by 10k distinct loaded scripts.
set -euo pipefail

cd "$(dirname "$0")/../../../.."
CLI=./src/valkey-cli
BENCH=./src/valkey-benchmark
MODULE=$PWD/src/modules/luawasm/libvalkeyluawasm.so
PORT=${PORT:-7812}
LOG=/tmp/luawasm-load-$PORT.log

field() { $CLI -p "$PORT" info "$1" | tr -d '\r' | sed -n "s/^$2:\(.*\)/\1/p"; }
usec() { $CLI -p "$PORT" info commandstats | tr -d '\r' | sed -n "s/^cmdstat_$1:.*usec_per_call=\([0-9.]*\).*/\1/p"; }

for engine in native wasm; do
    extra=()
    [ $engine = wasm ] && extra=(--loadmodule "$MODULE")
    rm -f "$LOG"
    start=$(date +%s%N)
    ./src/valkey-server --port "$PORT" --save '' --appendonly no --logfile "$LOG" ${extra[@]+"${extra[@]}"} &
    pid=$!
    until $CLI -p "$PORT" ping >/dev/null 2>&1; do sleep 0.005; done
    ready=$((($(date +%s%N) - start) / 1000000))
    echo "$engine start_to_ready_ms=$ready rss=$(field memory used_memory_rss) vm_total=$(field memory used_memory_vm_total)" \
        "linear=$(field lua lua_linear_memory_bytes)"

    $CLI -p "$PORT" config resetstat >/dev/null
    $BENCH -p "$PORT" -c 1 -n 10000 -r 1000000000 script load \
        "local x = '__rand_int__'; local t = {} for i = 1, 10 do t[i] = x .. i end return server.call('GET', t[1])" >/dev/null
    rss1=$(field memory used_memory_rss)
    echo "$engine script_load_usec=$(usec script\|load) scripts=$(field memory number_of_cached_scripts)" \
        "rss_after=$rss1 vm_eval=$(field memory used_memory_vm_eval) linear=$(field lua lua_linear_memory_bytes)"

    $BENCH -p "$PORT" -c 1 -n 2000 function load replace \
        "#!lua name=bench
server.register_function('f1', function(keys, args) return server.call('GET', keys[1]) end)
server.register_function('f2', function(keys, args) return #args end)" >/dev/null
    echo "$engine function_load_usec=$(usec function\|load)"
    $CLI -p "$PORT" shutdown nosave >/dev/null 2>&1 || true
    wait $pid || true
done
