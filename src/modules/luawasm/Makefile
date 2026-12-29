# Lua 5.1 scripting engine running inside a WASM sandbox (wasmtime).
#
#   ./fetch-deps.sh     # once: downloads pinned wasi-sdk and wasmtime C API into .deps/
#   make                # builds guest/lua.wasm and libvalkeyluawasm.so
#
# Load it in place of the built-in engine:
#   valkey-server --loadmodule src/modules/luawasm/libvalkeyluawasm.so
# The server only initializes its built-in Lua when no "lua" engine is
# registered yet, so the same valkey-server binary runs either engine.

uname_S := $(shell sh -c 'uname -s 2>/dev/null || echo not')

DEPS_DIR ?= $(CURDIR)/.deps
WASI_SDK ?= $(DEPS_DIR)/wasi-sdk
WASMTIME ?= $(DEPS_DIR)/wasmtime

SRC = ../../..
LUA_MOD = ../lua
LUA_SRC = $(SRC)/deps/lua/src

OPTIMIZATION ?= -O2
comma := ,

# ---------------------------------------------------------------- guest ----

WASM_CC = $(WASI_SDK)/bin/clang
# Lua raises errors with setjmp/longjmp. On WASM that is lowered to the
# exception-handling proposal (exnref encoding), which wasmtime supports.
# WASM objects have no common symbols, so the module API pointers that
# valkeymodule.h declares in every file are made weak instead.
# The guest is built with LTO, so code generation (and the sjlj lowering
# flags) happens at link time. It lets the Lua API functions (lua_type,
# lua_pushnumber, ...) inline into the engine module and libraries, which
# matters more here than natively because every wasm call also adjusts the
# shadow stack pointer global.
WASM_SJLJ = -mllvm -wasm-enable-sjlj -mllvm -wasm-use-legacy-eh=false
WASM_CFLAGS = --target=wasm32-wasip1 $(OPTIMIZATION) -flto -g0 \
	$(WASM_SJLJ) -mexception-handling \
	-D_WASI_EMULATED_PROCESS_CLOCKS -D_WASI_EMULATED_SIGNAL \
	-DLUA_ANSI -DENABLE_CJSON_GLOBAL '-DVALKEYMODULE_ATTR=__attribute__((weak))' -DSTATIC_LUA=0 -D_GNU_SOURCE \
	-I$(LUA_SRC) -I$(SRC)/deps/fpconv -I$(LUA_MOD) -W -Wall -Wno-unused-parameter
WASM_LDFLAGS = --target=wasm32-wasip1 $(OPTIMIZATION) -flto $(patsubst %,-Wl$(comma)%,$(WASM_SJLJ)) \
	-mexec-model=reactor -mexception-handling \
	-Wl,--export-dynamic -Wl,-z,stack-size=4194304 \
	-lsetjmp -lwasi-emulated-process-clocks -lwasi-emulated-signal \
	-Wl,--wrap=malloc,--wrap=free,--wrap=realloc,--wrap=calloc,--wrap=malloc_usable_size

LUA_CORE = lapi lcode ldebug ldo ldump lfunc lgc llex lmem lobject lopcodes lparser \
	lstate lstring ltable ltm lundump lvm lzio strbuf fpconv lauxlib lbaselib ldblib \
	lmathlib loslib ltablib lstrlib lua_cjson lua_struct lua_cmsgpack lua_bit
LUA_MOD_SRCS = $(wildcard $(LUA_MOD)/*.c)

GUEST_OBJS = \
	$(patsubst %,guest/obj/lua_%.o,$(LUA_CORE)) \
	$(patsubst $(LUA_MOD)/%.c,guest/obj/mod_%.o,$(LUA_MOD_SRCS)) \
	guest/obj/sha1.o guest/obj/rand.o guest/obj/fpconv_dtoa.o \
	guest/obj/guest_api.o guest/obj/guest_resp.o guest/obj/guest_malloc.o

guest/obj/lua_%.o: $(LUA_SRC)/%.c | guest/obj
	$(WASM_CC) $(WASM_CFLAGS) -c $< -o $@
# loslib.c only exposes os.clock to scripts, but still compiles the rest.
guest/obj/lua_loslib.o: WASM_CFLAGS += -DL_tmpnam=32
guest/obj/mod_%.o: $(LUA_MOD)/%.c | guest/obj
	$(WASM_CC) $(WASM_CFLAGS) -c $< -o $@
guest/obj/sha1.o: $(SRC)/src/sha1.c | guest/obj
	$(WASM_CC) $(WASM_CFLAGS) -c $< -o $@
guest/obj/rand.o: $(SRC)/src/rand.c | guest/obj
	$(WASM_CC) $(WASM_CFLAGS) -c $< -o $@
guest/obj/fpconv_dtoa.o: $(SRC)/deps/fpconv/fpconv_dtoa.c | guest/obj
	$(WASM_CC) $(WASM_CFLAGS) -c $< -o $@
guest/obj/%.o: guest/%.c abi.h | guest/obj
	$(WASM_CC) $(WASM_CFLAGS) -c $< -o $@
guest/obj:
	mkdir -p $@

guest/lua.wasm: $(GUEST_OBJS)
	$(WASM_CC) -o $@ $(GUEST_OBJS) $(WASM_LDFLAGS)

# ----------------------------------------------------------------- host ----

HOST_CFLAGS = -fPIC -W -Wall -Wno-unused-parameter -fno-common $(OPTIMIZATION) -std=gnu11 -D_GNU_SOURCE \
	-I$(WASMTIME)/include $(CFLAGS)
HOST_LDFLAGS = -shared -Wl,--exclude-libs,ALL -Wl,--gc-sections $(LDFLAGS)
HOST_LIBS = $(WASMTIME)/lib/libwasmtime.a -lpthread -ldl -lm

# The guest precompiled for this machine with the module's default engine
# configuration (host/config.h). The module falls back to compiling
# guest/lua.wasm at load time when wasmtime rejects it (other CPU features,
# signals-based-traps no).
host/precompile: host/precompile.c host/config.h
	$(CC) $(HOST_CFLAGS) -o $@ $< $(HOST_LIBS)

guest/lua.cwasm: guest/lua.wasm host/precompile
	host/precompile guest/lua.wasm $@

host/luawasm.o: host/luawasm.c host/config.h abi.h guest/lua.wasm guest/lua.cwasm
	$(CC) $(HOST_CFLAGS) -DLUAWASM_GUEST_PATH='"$(CURDIR)/guest/lua.wasm"' \
		-DLUAWASM_CWASM_PATH='"$(CURDIR)/guest/lua.cwasm"' -c $< -o $@

libvalkeyluawasm.so: host/luawasm.o
	$(CC) -o $@ $< $(HOST_LDFLAGS) $(HOST_LIBS)

all: libvalkeyluawasm.so

clean:
	rm -rf guest/obj guest/lua.wasm guest/lua.cwasm host/*.o host/precompile libvalkeyluawasm.so

.PHONY: all clean
.DEFAULT_GOAL := all
