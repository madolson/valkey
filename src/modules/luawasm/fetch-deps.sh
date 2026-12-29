#!/bin/sh
# Download the pinned toolchain and runtime used to build this module into
# .deps/: wasi-sdk (clang for wasm32-wasip1) and the wasmtime C API.
set -eu

WASI_SDK_VERSION=35
WASMTIME_VERSION=52.0.1

cd "$(dirname "$0")"
mkdir -p .deps/dl
if [ "$(uname -s)-$(uname -m)" != "Linux-x86_64" ]; then
    echo "fetch-deps.sh only pins x86_64 Linux builds; set WASI_SDK and WASMTIME for make instead" >&2
    exit 1
fi
arch=x86_64
wt_arch=x86_64
WASI_SDK_SHA256=92848e3c1e3ba924d88489232ab916af7e7ff143ae9dd5f0e437ee0ba4e88d72
WASMTIME_SHA256=a700878350b2bd6ac51396504acb7c5ef89817dd8e72f9e8a7be5888396c65e2

fetch() { # url file sha256
    if [ ! -f ".deps/dl/$2" ]; then
        curl -fsSL -o ".deps/dl/$2.tmp" "$1"
        mv ".deps/dl/$2.tmp" ".deps/dl/$2"
    fi
    echo "$3  .deps/dl/$2" | sha256sum -c -
}

ws=wasi-sdk-$WASI_SDK_VERSION.0-$arch-linux
fetch "https://github.com/WebAssembly/wasi-sdk/releases/download/wasi-sdk-$WASI_SDK_VERSION/$ws.tar.gz" "$ws.tar.gz" "$WASI_SDK_SHA256"
wt=wasmtime-v$WASMTIME_VERSION-$wt_arch-linux-c-api
fetch "https://github.com/bytecodealliance/wasmtime/releases/download/v$WASMTIME_VERSION/$wt.tar.xz" "$wt.tar.xz" "$WASMTIME_SHA256"

[ -d ".deps/$ws" ] || tar -C .deps -xzf ".deps/dl/$ws.tar.gz"
[ -d ".deps/$wt" ] || tar -C .deps -xJf ".deps/dl/$wt.tar.xz"
ln -sfn "$ws" .deps/wasi-sdk
ln -sfn "$wt" .deps/wasmtime
echo "wasi-sdk $WASI_SDK_VERSION and wasmtime $WASMTIME_VERSION are in $(pwd)/.deps"
