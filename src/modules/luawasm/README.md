# Lua scripting engine in a WASM sandbox

`libvalkeyluawasm.so` registers a `LUA` scripting engine that runs Lua 5.1 compiled to
WebAssembly inside [wasmtime](https://wasmtime.dev). It serves `EVAL`/`EVALSHA`/`SCRIPT`,
`FUNCTION`/`FCALL` and the Lua debugger exactly like the built-in engine, because it *is* the
built-in engine: `src/modules/lua/*.c` and `deps/lua` are compiled unchanged to
`wasm32-wasip1` and linked with a small shim that implements the module API on top of
host imports.

## Build and run

```sh
cd src/modules/luawasm
./fetch-deps.sh   # pinned wasi-sdk 35 and wasmtime 52.0.1 C API into .deps/ (x86_64 Linux)
make              # guest/lua.wasm, guest/lua.cwasm, then libvalkeyluawasm.so with both embedded
../../valkey-server --loadmodule $PWD/libvalkeyluawasm.so
```

On hosts with glibc older than 2.27 (Amazon Linux 2 has 2.26) the prebuilt wasi-sdk
`clang` and `wasm-ld` do not start. They were run there by pointing them at a newer
loader and libc with patchelf:

```sh
for b in .deps/wasi-sdk/bin/clang-[0-9]* .deps/wasi-sdk/bin/lld; do
    patchelf --set-interpreter /opt/vsc-sysroot/lib64/ld-linux-x86-64.so.2 \
             --set-rpath '$ORIGIN/../lib:/opt/vsc-sysroot/lib64' "$(readlink -f "$b")"
done
```

`/opt/vsc-sysroot` is any directory holding glibc 2.27 or newer. The host side
(`libvalkeyluawasm.so`, `host/precompile`) builds with the system compiler.

The server initializes its built-in Lua only when no `lua` engine is registered yet
(`src/server.c`, `scriptingEngineManagerFind("lua")`), so the same binary runs either engine.
Tests run against it with `./runtest --config loadmodule /abs/path/libvalkeyluawasm.so`.

Module arguments:

| Argument | Default | Meaning |
|---|---|---|
| `max-memory-mb <n>` | 0 (wasm32 limit, 4 GiB) | Hard cap on the guest's linear memory. |
| `signals-based-traps <yes\|no>` | yes | Let wasmtime use guard pages and SIGSEGV/SIGILL handlers instead of explicit bounds checks in JIT code. wasmtime installs its handlers when the module loads, on top of the server's crash handler, and passes faults outside guest code on to it. `no` costs about 25% on CPU-bound scripts. |
| `perfmap <yes\|no>` | no | Write `/tmp/perf-<pid>.map` so `perf` can name JIT-compiled guest functions. |

`INFO lua` reports `lua_poisoned` and `lua_linear_memory_bytes`.

## Layout

| File | Side | Role |
|---|---|---|
| `abi.h` | both | Layout of every struct that crosses the boundary, errno codes. |
| `guest/guest_api.c` | guest | `ValkeyModule_*` implementations bound by `ValkeyModule_Init()`, imports, exports. |
| `guest/guest_malloc.c` | guest | Slab allocator for objects up to 512 bytes in front of dlmalloc (`--wrap=malloc` etc.). |
| `guest/guest_resp.c` | guest | `src/resp_parser.c` (included unchanged) plus the reply-handler dispatch from `src/call_reply.c`. |
| `host/luawasm.c` | host | wasmtime setup, import implementations, engine callbacks. |
| `host/config.h` | host | wasmtime engine configuration, shared with the precompiler. |
| `host/precompile.c` | build | Compiles `guest/lua.wasm` to `guest/lua.cwasm` at build time. |
| `bench/bench.sh` | - | Native vs WASM benchmark on one box. |

**Precompiled guest.** The build runs `host/precompile` to compile the guest with
Cranelift for the build machine and embeds the artifact next to `lua.wasm`. Loading it
takes a few milliseconds instead of a few hundred and skips the compiler's memory.
wasmtime rejects the artifact when the engine configuration or CPU features differ (for
example `signals-based-traps no`, or a module built on a newer CPU); the module then logs
that and compiles `lua.wasm` at load time as before.

## Boundary

Only i32/i64/f64 cross. Guest pointers are offsets into linear memory; the host
dereferences them only through `gp()`/`gstr()`, which bounds-check against the current
memory size (re-read on every access because memory can grow during any call into the
guest). A bad pointer traps the guest.

**Host objects.** Contexts, the runtime ctx, users, call replies and server-info handles
stay on the host. The guest sees 32-bit handles from a host table. The context passed to
the guest's `OnLoad` is the one exception: `ValkeyModule_Init()` reads the `GetApi` pointer
from `((void **)ctx)[0]`, so it is a small guest struct that maps back to a handle.

**Strings.** `ValkeyModuleString` is a guest struct (`vkwString`: ptr, len, cap, flags), so
`CreateString`, `StringPtrLen`, `StringAppendBuffer`, `CreateStringPrintf` and friends never
leave the guest. Strings become host strings only when handed to the host
(command arguments, compiled function names, errors).

**Calls into the engine.** `KEYS`/`ARGV` and source code are copied into a reusable guest
scratch buffer in one block: `uint32 argv[n]`, `vkwString strs[n]`, then the bytes, each
NUL-terminated, flagged borrowed. One export call (`vkw_call`) runs the unmodified
`luaCallFunction`.

**`server.call`.** The Lua module calls `ValkeyModule_CallArgv` with reply handlers. The
guest's `CallArgv` makes one import call: the host converts the guest `argv` to host
strings, runs the real `CallArgv` with only an `onRespAvailable` handler, copies the raw
RESP reply into a 16 KiB guest buffer (or a buffer it allocates through the guest's
`vkw_malloc` when larger) and returns 0 so the host skips its own parse. The guest then
walks the reply with the server's own parser and invokes the Lua module's handlers
locally. So a `server.call` costs one crossing regardless of reply size, plus a nested
`vkw_malloc` for replies over 16 KiB.

**errno.** Linux and WASI number errno differently. `CallArgv` and `ACLCheckPermissions`
results carry `VKW_ERRNO_*` codes that the guest maps back, both the errno seen by reply
handlers and the final one.

**Replies to the client.** `ValkeyModule_ReplyWith*` and `ReplySet*Length` append a record
(`vkwReplyOp` in `abi.h`) to a 64 KiB guest buffer. One `reply_batch` import replays the
buffer through the real API. The guest flushes it when it fills or the context changes,
before any import that runs server code (`Call`, `CallArgv`, execution state, debugger),
and before the engine exports return. A string too large for the buffer flushes it and
goes through its own import.

**Variadic APIs** (`Log`, `ReplyWithErrorFormat`, `ReplyWithCustomErrorFormat`,
`CreateStringPrintf`, `Call`) are formatted or parsed in the guest and cross as plain
buffers.

**Debugger.** The guest's command table is copied to host memory once. Each host command
calls a single trampoline that forwards `argv` to the guest handler. `ProcessCommands` runs
on the host and calls back into the guest while the script is suspended in the import.

## Runtime behavior

- **Timeouts and `SCRIPT KILL`/`FUNCTION KILL`** use the Lua module's own count hook
  (every 100k instructions) calling `GetFunctionExecutionState` through an import, which
  processes events like the native engine does. wasmtime epochs/fuel are not used.
- **Re-entrancy.** While the guest is suspended in an import, the host may call back into
  it (debugger commands, `INFO` reading engine memory during a busy script). Those calls
  use the caller's store context.
- **Threads.** The store is single threaded. `free_function` and the lazy env-reset
  callback, which the core runs on the lazyfree thread for `FLUSH ASYNC` and
  `FUNCTION RESTORE`, are queued and run in order on the main thread at the next engine
  entry.
- **Traps** (bad pointer, guest assertion, guest out of memory outside Lua, stack
  overflow) never crash the server. The engine is marked poisoned: every later call
  replies with an error and `INFO lua` shows `lua_poisoned:1`. Restarting the server is
  the only recovery.
- **Memory cap.** Lua allocation failures inside the cap become the normal
  `not enough memory` script error. Lua 5.1 has no emergency GC, so garbage left by the
  failing script can make the next scripts fail the same way until GC catches up or
  `SCRIPT FLUSH` runs. Before an async reset the old state is fully collected, because
  Lua 5.1 never returns if allocation fails while creating a state.
- **Sandbox.** The Lua-level sandbox (allow lists, read-only globals) is the module's own.
  Underneath, the guest has no WASI preopens, environment or arguments; only stderr is
  inherited, for Lua's panic message.
- **Memory reporting.** `used_memory_vm_eval`/`used_memory_vm_functions` report the Lua
  heap, as natively. Linear memory never shrinks; it is reported as
  `lua_linear_memory_bytes`.
