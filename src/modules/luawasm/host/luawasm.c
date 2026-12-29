/*
 * Copyright (c) Valkey Contributors
 * All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Host side of the WASM Lua engine.
 *
 * The Lua engine module (src/modules/lua) and Lua 5.1 (deps/lua) are compiled
 * to a single wasm32-wasip1 reactor (guest/lua.wasm), embedded in this shared
 * object and run by wasmtime. This file:
 *
 *   - instantiates the guest in one wasmtime store,
 *   - implements the "valkey" imports the guest's module API shim calls
 *     (guest/guest_api.c) on top of the real module API,
 *   - registers a "LUA" scripting engine whose callbacks marshal their
 *     arguments into linear memory and call the guest's exports.
 *
 * Every guest pointer the host dereferences goes through gp()/gstr(), which
 * bounds-check it against the current size of linear memory. A bad pointer
 * traps the guest instead of touching host memory.
 *
 * Module arguments:
 *   max-memory-mb <n>          Linear memory cap (default 0: the wasm32 limit, 4 GiB).
 *   signals-based-traps <yes|no>  Use guard pages and signal handlers for
 *                              bounds checks (default yes, see README).
 *   perfmap <yes|no>           Write /tmp/perf-<pid>.map so perf can name JIT code.
 */

#include "../../../valkeymodule.h"
#include "../abi.h"
#include "config.h"

#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/mman.h>
#include <unistd.h>
#include <wasi.h>
#include <wasm.h>
#include <wasmtime.h>

/* The guest, and the same guest precompiled by host/precompile.c, are linked
 * into this object so loading the module is one file. */
__asm__(".section .rodata\n"
        ".global luawasm_guest_start\n"
        ".global luawasm_guest_end\n"
        ".balign 16\n"
        "luawasm_guest_start:\n"
        ".incbin \"" LUAWASM_GUEST_PATH "\"\n"
        "luawasm_guest_end:\n"
        ".global luawasm_cwasm_start\n"
        ".global luawasm_cwasm_end\n"
        ".balign 16\n"
        "luawasm_cwasm_start:\n"
        ".incbin \"" LUAWASM_CWASM_PATH "\"\n"
        "luawasm_cwasm_end:\n"
        ".previous\n");
extern const uint8_t luawasm_guest_start[];
extern const uint8_t luawasm_guest_end[];
extern const uint8_t luawasm_cwasm_start[];
extern const uint8_t luawasm_cwasm_end[];

#define ENGINE_NAME "LUA"

/* ------------------------------------------------------------------------- */
/* Runtime state                                                             */
/* ------------------------------------------------------------------------- */

static wasm_engine_t *wt_engine;
static wasmtime_module_t *wt_module;
static wasmtime_store_t *wt_store;
static wasmtime_linker_t *wt_linker;
static wasmtime_instance_t wt_instance;
static wasmtime_memory_t wt_memory;

/* The context used to call into the guest and to access its memory. While
 * the guest is suspended in an import, this is the caller's context, so
 * re-entrant calls (debugger commands, INFO during a busy script) go through
 * it rather than through the store. */
static wasmtime_context_t *cur;

/* Linear memory base and size, cached. The engine is configured so memory
 * never moves, so the base is fixed. Memory never shrinks either, so a cached
 * size is a lower bound: an access past it re-reads the size before failing. */
static uint8_t *mem_base;
static size_t mem_size;

static void memRefresh(void) {
    mem_base = wasmtime_memory_data(cur, &wt_memory);
    mem_size = wasmtime_memory_data_size(cur, &wt_memory);
}

static int poisoned = 0; /* Set after a guest trap; the guest state is no longer trusted. */
static pthread_t main_thread;

enum {
    EX_MALLOC,
    EX_FREE,
    EX_SCRATCH,
    EX_ONLOAD,
    EX_ONUNLOAD,
    EX_COMPILE,
    EX_FREE_STRING,
    EX_CALL,
    EX_FREE_FUNCTION,
    EX_FUNCTION_OVERHEAD,
    EX_RESET_ENV,
    EX_RUN_LAZY_RESET,
    EX_MEMORY_INFO,
    EX_DBG_ENABLE,
    EX_DBG_DISABLE,
    EX_DBG_START,
    EX_DBG_END,
    EX_DBG_CMD,
    EX_COUNT
};
static const char *export_names[EX_COUNT] = {
    "vkw_malloc",
    "vkw_free",
    "vkw_scratch",
    "vkw_onload",
    "vkw_onunload",
    "vkw_compile",
    "vkw_free_string",
    "vkw_call",
    "vkw_free_function",
    "vkw_function_overhead",
    "vkw_reset_env",
    "vkw_run_lazy_reset",
    "vkw_memory_info",
    "vkw_debugger_enable",
    "vkw_debugger_disable",
    "vkw_debugger_start",
    "vkw_debugger_end",
    "vkw_debugger_cmd",
};
static wasmtime_func_t exports[EX_COUNT];

static void logError(const char *what, wasmtime_error_t *err, wasm_trap_t *trap) {
    wasm_byte_vec_t msg = {0};
    if (err) {
        wasmtime_error_message(err, &msg);
        wasmtime_error_delete(err);
    } else if (trap) {
        wasm_trap_message(trap, &msg);
        wasm_trap_delete(trap);
    }
    ValkeyModule_Log(NULL, "warning", "luawasm: %s: %.*s", what, (int)msg.size, msg.data ? msg.data : "");
    wasm_byte_vec_delete(&msg);
}

/* Call a guest export. args holds the parameters on entry and the result
 * (if any) in args[0] on return. Returns 0 on success. A trap poisons the
 * engine: guest invariants (Lua state, malloc) may be broken mid-update. */
static int gcall(int ex, wasmtime_val_raw_t *args, size_t nargs) {
    if (poisoned) return -1;
    wasm_trap_t *trap = NULL;
    wasmtime_error_t *err = wasmtime_func_call_unchecked(cur, &exports[ex], args, nargs, &trap);
    if (err || trap) {
        logError(export_names[ex], err, trap);
        poisoned = 1;
        return -1;
    }
    return 0;
}

/* ------------------------------------------------------------------------- */
/* Linear memory access                                                      */
/* ------------------------------------------------------------------------- */

static inline void *gp(uint32_t p, uint64_t len) {
    if (p == 0) return NULL;
    if ((uint64_t)p + len > mem_size) {
        memRefresh();
        if ((uint64_t)p + len > mem_size) return NULL;
    }
    return mem_base + p;
}

/* A NUL-terminated guest string, or NULL if it runs past linear memory. */
static const char *gstr(uint32_t p) {
    if (p == 0) return NULL;
    if (p >= mem_size || !memchr(mem_base + p, '\0', mem_size - p)) {
        memRefresh();
        if (p >= mem_size || !memchr(mem_base + p, '\0', mem_size - p)) return NULL;
    }
    return (const char *)mem_base + p;
}

static uint32_t gmalloc(size_t n) {
    wasmtime_val_raw_t a[1] = {{.i32 = (int32_t)n}};
    if (gcall(EX_MALLOC, a, 1)) return 0;
    return (uint32_t)a[0].i32;
}

static void gfree(uint32_t p) {
    if (!p) return;
    wasmtime_val_raw_t a[1] = {{.i32 = (int32_t)p}};
    gcall(EX_FREE, a, 1);
}

/* The guest's scratch buffers only change in vkw_scratch, so the host keeps
 * their address and size and calls it only to grow one. */
static uint32_t scratch_ptr[2], scratch_cap[2];

static uint32_t gscratch(int which, size_t n) {
    if (n <= scratch_cap[which]) return scratch_ptr[which];
    wasmtime_val_raw_t a[2] = {{.i32 = which}, {.i32 = (int32_t)n}};
    if (gcall(EX_SCRATCH, a, 2)) return 0;
    scratch_ptr[which] = (uint32_t)a[0].i32;
    scratch_cap[which] = scratch_ptr[which] ? n : 0;
    return scratch_ptr[which];
}

/* Host copy of a guest ValkeyModuleString. */
static ValkeyModuleString *gstringToHost(uint32_t sp) {
    vkwString *s = gp(sp, sizeof(*s));
    if (!s) return NULL;
    vkwString v = *s;
    const char *p = gp(v.ptr, v.len);
    if (!p) return NULL;
    return ValkeyModule_CreateString(NULL, p, v.len);
}

/* Write strings into a guest block laid out as:
 *   uint32_t argv[n]; vkwString strs[n]; bytes...
 * Returns the guest address of argv, or 0. The strings are borrowed. */
static uint32_t marshalStrings(int which, ValkeyModuleString **v, size_t n) {
    size_t bytes = 0;
    for (size_t i = 0; i < n; i++) {
        size_t l;
        ValkeyModule_StringPtrLen(v[i], &l);
        bytes += l + 1;
    }
    size_t hdr = n * (sizeof(uint32_t) + sizeof(vkwString));
    uint32_t block = gscratch(which, hdr + bytes + 1);
    if (!block) return 0;
    uint8_t *b = gp(block, hdr + bytes + 1);
    if (!b) return 0;
    uint32_t *argv = (uint32_t *)b;
    vkwString *strs = (vkwString *)(b + n * sizeof(uint32_t));
    uint32_t off = block + hdr;
    uint8_t *dst = b + hdr;
    for (size_t i = 0; i < n; i++) {
        size_t l;
        const char *p = ValkeyModule_StringPtrLen(v[i], &l);
        memcpy(dst, p, l);
        dst[l] = '\0';
        strs[i] = (vkwString){.ptr = off, .len = l, .cap = l, .flags = VKW_STR_BORROWED};
        argv[i] = block + n * sizeof(uint32_t) + i * sizeof(vkwString);
        dst += l + 1;
        off += l + 1;
    }
    return block;
}

/* Host strings for a guest argv array (array of vkwString pointers), in buf
 * when argc fits (ARGV_STACK) or in a new allocation. The caller frees them
 * with freeHostArgv(). */
#define ARGV_STACK 16

static ValkeyModuleString **hostArgv(uint32_t argvp, int argc, ValkeyModuleString **buf) {
    if (argc < 0) return NULL;
    uint32_t *gv = gp(argvp, (uint64_t)argc * sizeof(uint32_t));
    if (!gv && argc) return NULL;
    ValkeyModuleString **argv = argc <= ARGV_STACK ? buf : ValkeyModule_Alloc(sizeof(*argv) * argc);
    for (int i = 0; i < argc; i++) {
        argv[i] = gstringToHost(gv[i]);
        if (!argv[i]) {
            for (int j = 0; j < i; j++) ValkeyModule_FreeString(NULL, argv[j]);
            if (argv != buf) ValkeyModule_Free(argv);
            return NULL;
        }
    }
    return argv;
}

static void freeHostArgv(ValkeyModuleString **argv, int argc, ValkeyModuleString **buf) {
    for (int i = 0; i < argc; i++) ValkeyModule_FreeString(NULL, argv[i]);
    if (argv != buf) ValkeyModule_Free(argv);
}

/* ------------------------------------------------------------------------- */
/* Handles: host pointers the guest refers to by number                      */
/* ------------------------------------------------------------------------- */

static void **handles = NULL;
static uint32_t handles_cap = 0;
static uint32_t free_head = 0; /* 1-based index of first free slot, 0 if none */

static uint32_t hput(void *p) {
    if (!p) return 0;
    if (!free_head) {
        uint32_t ncap = handles_cap ? handles_cap * 2 : 64;
        handles = realloc(handles, ncap * sizeof(void *));
        for (uint32_t i = handles_cap; i < ncap; i++)
            handles[i] = (void *)(uintptr_t)(i + 1 < ncap ? ((uintptr_t)(i + 2) << 1) | 1 : 1);
        free_head = handles_cap + 1;
        handles_cap = ncap;
    }
    uint32_t h = free_head;
    uintptr_t next = (uintptr_t)handles[h - 1];
    free_head = (uint32_t)(next >> 1);
    handles[h - 1] = p;
    return h;
}

/* Free slots store (next << 1) | 1; real pointers are at least 2-aligned. */
static void *hget(uint32_t h) {
    if (h == 0 || h > handles_cap) return NULL;
    uintptr_t v = (uintptr_t)handles[h - 1];
    if (v & 1) return NULL;
    return (void *)v;
}

static void hdel(uint32_t h) {
    if (!hget(h)) return;
    handles[h - 1] = (void *)(((uintptr_t)free_head << 1) | 1);
    free_head = h;
}

/* ------------------------------------------------------------------------- */
/* Imports                                                                   */
/* ------------------------------------------------------------------------- */

#define IMPORT_FN(name) static wasm_trap_t *imp_##name(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *a, size_t n)
#define ENTER()                          \
    (void)env;                           \
    (void)n;                             \
    wasmtime_context_t *saved_cur = cur; \
    cur = wasmtime_caller_context(caller)
#define LEAVE() cur = saved_cur
#define TRAP(msg)                                   \
    do {                                            \
        LEAVE();                                    \
        return wasmtime_trap_new(msg, strlen(msg)); \
    } while (0)
#define RET_I32(v) a[0].i32 = (int32_t)(v)
#define RET_I64(v) a[0].i64 = (int64_t)(v)
#define A32(i) ((uint32_t)a[i].i32)
#define CTXARG(i) ((ValkeyModuleCtx *)hget(A32(i)))

IMPORT_FN(log) {
    ENTER();
    const char *level = gstr(A32(1));
    const char *msg = gp(A32(2), A32(3));
    if (!level || (!msg && A32(3))) TRAP("log: bad pointer");
    ValkeyModule_Log(CTXARG(0), level, "%.*s", (int)A32(3), msg ? msg : "");
    LEAVE();
    return NULL;
}

/* A failed guest assertion stops the guest, not the server. */
IMPORT_FN(assert_fail) {
    ENTER();
    const char *e = gstr(A32(0));
    const char *f = gstr(A32(1));
    ValkeyModule_Log(NULL, "warning", "luawasm: guest assertion failed: %s (%s:%d)", e ? e : "?", f ? f : "?",
                     a[2].i32);
    TRAP("guest assertion failed");
}

IMPORT_FN(set_module_options) {
    ENTER();
    ValkeyModule_SetModuleOptions(CTXARG(0), a[1].i32);
    LEAVE();
    return NULL;
}

static ValkeyModuleScriptingEngineMethods host_methods;

IMPORT_FN(register_engine) {
    ENTER();
    const char *name = gstr(A32(1));
    if (!name) TRAP("register_engine: bad pointer");
    RET_I32(ValkeyModule_RegisterScriptingEngine(CTXARG(0), name, NULL, &host_methods));
    LEAVE();
    return NULL;
}

IMPORT_FN(unregister_engine) {
    ENTER();
    const char *name = gstr(A32(1));
    if (!name) TRAP("unregister_engine: bad pointer");
    RET_I32(ValkeyModule_UnregisterScriptingEngine(CTXARG(0), name));
    LEAVE();
    return NULL;
}

IMPORT_FN(call) {
    ENTER();
    const char *cmd = gstr(A32(1));
    const char *flags = gstr(A32(2));
    int argc = a[4].i32;
    if (!cmd || !flags || strlen(flags) > 30) TRAP("call: bad pointer");
    ValkeyModuleString *argv_buf[ARGV_STACK];
    ValkeyModuleString **argv = hostArgv(A32(3), argc, argv_buf);
    if (!argv) TRAP("call: bad argv");
    char fmt[34];
    snprintf(fmt, sizeof(fmt), "v%s", flags);
    ValkeyModuleCallReply *r = ValkeyModule_Call(CTXARG(0), cmd, fmt, argv, (size_t)argc);
    freeHostArgv(argv, argc, argv_buf);
    RET_I32(hput(r));
    LEAVE();
    return NULL;
}

IMPORT_FN(reply_type) {
    ENTER();
    RET_I32(ValkeyModule_CallReplyType(hget(A32(0))));
    LEAVE();
    return NULL;
}

IMPORT_FN(reply_length) {
    ENTER();
    RET_I32(ValkeyModule_CallReplyLength(hget(A32(0))));
    LEAVE();
    return NULL;
}

/* Elements are owned by their root reply; their handles are not tracked for
 * release, matching the module API where they are freed with the root. */
IMPORT_FN(reply_element) {
    ENTER();
    RET_I32(hput(ValkeyModule_CallReplyArrayElement(hget(A32(0)), A32(1))));
    LEAVE();
    return NULL;
}

IMPORT_FN(reply_string) {
    ENTER();
    size_t len = 0;
    const char *s = ValkeyModule_CallReplyStringPtr(hget(A32(0)), &len);
    uint32_t cap = A32(2);
    char *dst = gp(A32(1), cap);
    if (!dst) TRAP("reply_string: bad pointer");
    if (s) memcpy(dst, s, len < cap ? len : cap);
    RET_I32(s ? len : 0);
    LEAVE();
    return NULL;
}

IMPORT_FN(reply_free) {
    ENTER();
    ValkeyModuleCallReply *r = hget(A32(0));
    ValkeyModule_FreeCallReply(r);
    hdel(A32(0));
    LEAVE();
    return NULL;
}

static int errnoToCode(int e) {
    switch (e) {
    case 0: return VKW_ERRNO_NONE;
    case EAGAIN: return VKW_ERRNO_EAGAIN;
    case EBADF: return VKW_ERRNO_EBADF;
    case EINVAL: return VKW_ERRNO_EINVAL;
    case ENOENT: return VKW_ERRNO_ENOENT;
    case EPERM: return VKW_ERRNO_EPERM;
    case EROFS: return VKW_ERRNO_EROFS;
    case ENETDOWN: return VKW_ERRNO_ENETDOWN;
    case ENOTSUP: return VKW_ERRNO_ENOTSUP;
    case EACCES: return VKW_ERRNO_EACCES;
    case ENOSPC: return VKW_ERRNO_ENOSPC;
    case ESPIPE: return VKW_ERRNO_ESPIPE;
    default: return VKW_ERRNO_OTHER;
    }
}

typedef struct {
    uint32_t res; /* guest vkwCallResult* */
    int failed;
} callArgvCtx;

/* Copy the raw RESP reply into the guest and skip the host-side parse; the
 * guest parses it with the same parser (see guest/guest_resp.c). */
static int callArgvOnResp(void *ctx, ValkeyModuleCtx *mctx, const char *proto, size_t proto_len) {
    (void)mctx;
    callArgvCtx *c = ctx;
    int dispatch_errno = errnoToCode(errno);
    vkwCallResult *r = gp(c->res, sizeof(*r));
    if (!r) {
        c->failed = 1;
        return 0;
    }
    uint32_t buf = r->buf, cap = r->cap, allocated = 0;
    if (proto_len + 1 > cap) {
        buf = gmalloc(proto_len + 1);
        allocated = 1;
    }
    char *dst = buf ? gp(buf, proto_len + 1) : NULL;
    r = gp(c->res, sizeof(*r)); /* gmalloc may have grown memory */
    if (!dst || !r) {
        c->failed = 1;
        return 0;
    }
    memcpy(dst, proto, proto_len);
    dst[proto_len] = '\0';
    r->buf = buf;
    r->len = proto_len;
    r->allocated = allocated;
    r->dispatch_errno = dispatch_errno;
    return 0;
}

static ValkeyModuleReplyHandlers call_argv_handlers = {
    .version = VALKEYMODULE_REPLY_HANDLERS_VERSION,
    .onRespAvailable = callArgvOnResp,
};

IMPORT_FN(call_argv) {
    ENTER();
    int argc = a[2].i32;
    ValkeyModuleString *argv_buf[ARGV_STACK];
    ValkeyModuleString **argv = hostArgv(A32(1), argc, argv_buf);
    if (!argv) TRAP("call_argv: bad argv");
    callArgvCtx c = {.res = A32(4), .failed = 0};
    vkwCallResult *r = gp(c.res, sizeof(*r));
    if (!r) {
        freeHostArgv(argv, argc, argv_buf);
        TRAP("call_argv: bad result pointer");
    }
    r->len = 0;
    r->allocated = 0;
    errno = 0;
    int ret = ValkeyModule_CallArgv(CTXARG(0), argv, argc, a[3].i32, &call_argv_handlers, &c);
    int final_errno = errnoToCode(errno);
    freeHostArgv(argv, argc, argv_buf);
    if (c.failed || poisoned) TRAP("call_argv: failed to copy reply into guest");
    r = gp(c.res, sizeof(*r));
    if (!r) TRAP("call_argv: bad result pointer");
    r->final_errno = final_errno;
    r->ret = ret;
    LEAVE();
    return NULL;
}

IMPORT_FN(server_info) {
    ENTER();
    const char *section = gstr(A32(1));
    if (!section) TRAP("server_info: bad pointer");
    RET_I32(hput(ValkeyModule_GetServerInfo(CTXARG(0), section)));
    LEAVE();
    return NULL;
}

IMPORT_FN(server_info_field) {
    ENTER();
    const char *field = gstr(A32(1));
    uint32_t cap = A32(3);
    char *dst = gp(A32(2), cap);
    if (!field || !dst) TRAP("server_info_field: bad pointer");
    const char *v = ValkeyModule_ServerInfoGetFieldC(hget(A32(0)), field);
    if (!v) {
        RET_I32(-1);
    } else {
        size_t len = strlen(v);
        memcpy(dst, v, len < cap ? len : cap);
        RET_I32(len);
    }
    LEAVE();
    return NULL;
}

IMPORT_FN(server_info_free) {
    ENTER();
    ValkeyModule_FreeServerInfo(CTXARG(0), hget(A32(1)));
    hdel(A32(1));
    LEAVE();
    return NULL;
}

IMPORT_FN(selected_db) {
    ENTER();
    RET_I32(ValkeyModule_GetSelectedDb(CTXARG(0)));
    LEAVE();
    return NULL;
}

IMPORT_FN(current_user_name) {
    ENTER();
    uint32_t cap = A32(2);
    char *dst = gp(A32(1), cap);
    if (!dst) TRAP("current_user_name: bad pointer");
    ValkeyModuleString *name = ValkeyModule_GetCurrentUserName(CTXARG(0));
    size_t len = 0;
    const char *p = name ? ValkeyModule_StringPtrLen(name, &len) : "";
    memcpy(dst, p, len < cap ? len : cap);
    if (name) ValkeyModule_FreeString(NULL, name);
    RET_I32(len);
    LEAVE();
    return NULL;
}

IMPORT_FN(user_from_name) {
    ENTER();
    const char *p = gp(A32(0), A32(1));
    if (!p) TRAP("user_from_name: bad pointer");
    ValkeyModuleString *name = ValkeyModule_CreateString(NULL, p, A32(1));
    RET_I32(hput(ValkeyModule_GetModuleUserFromUserName(name)));
    ValkeyModule_FreeString(NULL, name);
    LEAVE();
    return NULL;
}

IMPORT_FN(free_user) {
    ENTER();
    ValkeyModuleUser *u = hget(A32(0));
    int r = u ? ValkeyModule_FreeModuleUser(u) : VALKEYMODULE_ERR;
    hdel(A32(0));
    RET_I32(r);
    LEAVE();
    return NULL;
}

IMPORT_FN(acl_check) {
    ENTER();
    int argc = a[2].i32;
    ValkeyModuleString *argv_buf[ARGV_STACK];
    ValkeyModuleString **argv = hostArgv(A32(1), argc, argv_buf);
    if (!argv) TRAP("acl_check: bad argv");
    /* 0 on success, otherwise 1 + the VKW_ERRNO_* code the caller checks. */
    errno = 0;
    int r = ValkeyModule_ACLCheckPermissions(hget(A32(0)), argv, argc, a[3].i32, NULL);
    RET_I32(r == VALKEYMODULE_OK ? 0 : 1 + errnoToCode(errno));
    freeHostArgv(argv, argc, argv_buf);
    LEAVE();
    return NULL;
}

IMPORT_FN(exec_state) {
    ENTER();
    RET_I32(ValkeyModule_GetFunctionExecutionState(hget(A32(0))));
    LEAVE();
    return NULL;
}

/* update_stats: -1 ReplyWithError, -2 ReplyWithErrorFormat, 0/1 custom. */
IMPORT_FN(reply_error) {
    ENTER();
    const char *msg = gp(A32(2), (uint64_t)A32(3) + 1);
    if (!msg || msg[A32(3)] != '\0') TRAP("reply_error: bad pointer");
    ValkeyModuleCtx *ctx = CTXARG(0);
    int mode = a[1].i32;
    if (mode == -1)
        RET_I32(ValkeyModule_ReplyWithError(ctx, msg));
    else if (mode == -2)
        RET_I32(ValkeyModule_ReplyWithErrorFormat(ctx, "%s", msg));
    else
        RET_I32(ValkeyModule_ReplyWithCustomErrorFormat(ctx, mode, "%s", msg));
    LEAVE();
    return NULL;
}

IMPORT_FN(reply_simple_string) {
    ENTER();
    const char *msg = gp(A32(1), (uint64_t)A32(2) + 1);
    if (!msg || msg[A32(2)] != '\0') TRAP("reply_simple_string: bad pointer");
    RET_I32(ValkeyModule_ReplyWithSimpleString(CTXARG(0), msg));
    LEAVE();
    return NULL;
}

IMPORT_FN(reply_string_buffer) {
    ENTER();
    const char *buf = A32(2) ? gp(A32(1), A32(2)) : "";
    if (!buf) TRAP("reply_string_buffer: bad pointer");
    RET_I32(ValkeyModule_ReplyWithStringBuffer(CTXARG(0), buf, A32(2)));
    LEAVE();
    return NULL;
}

IMPORT_FN(reply_bignumber) {
    ENTER();
    const char *buf = gp(A32(1), A32(2));
    if (!buf) TRAP("reply_bignumber: bad pointer");
    RET_I32(ValkeyModule_ReplyWithBigNumber(CTXARG(0), buf, A32(2)));
    LEAVE();
    return NULL;
}

IMPORT_FN(reply_verbatim) {
    ENTER();
    const char *buf = A32(2) ? gp(A32(1), A32(2)) : "";
    const char *ext = gp(A32(3), 3);
    if (!buf || !ext) TRAP("reply_verbatim: bad pointer");
    RET_I32(ValkeyModule_ReplyWithVerbatimStringType(CTXARG(0), buf, A32(2), ext));
    LEAVE();
    return NULL;
}

static void replyAggregate(ValkeyModuleCtx *ctx, int kind, long len) {
    switch (kind) {
    case 0: ValkeyModule_ReplyWithArray(ctx, len); break;
    case 1: ValkeyModule_ReplyWithMap(ctx, len); break;
    default: ValkeyModule_ReplyWithSet(ctx, len); break;
    }
}

static void replySetLength(ValkeyModuleCtx *ctx, int kind, long len) {
    switch (kind) {
    case 0: ValkeyModule_ReplySetArrayLength(ctx, len); break;
    case 1: ValkeyModule_ReplySetMapLength(ctx, len); break;
    default: ValkeyModule_ReplySetSetLength(ctx, len); break;
    }
}

/* A buffer of vkwReplyOp records (see abi.h), replayed in order. */
IMPORT_FN(reply_batch) {
    ENTER();
    ValkeyModuleCtx *ctx = CTXARG(0);
    uint32_t len = A32(2);
    const uint8_t *buf = gp(A32(1), len);
    if (!buf) TRAP("reply_batch: bad pointer");
    size_t off = 0;
    while (off < len) {
        if (len - off < sizeof(vkwReplyOp)) TRAP("reply_batch: truncated record");
        const vkwReplyOp *r = (const vkwReplyOp *)(buf + off);
        const char *str = (const char *)(r + 1);
        int is_str = r->op >= VKW_REPLY_STRING;
        size_t size = is_str ? VKW_REPLY_OP_SIZE((size_t)r->len) : sizeof(vkwReplyOp);
        if (size > len - off || (is_str && str[r->len] != '\0')) TRAP("reply_batch: truncated record");
        switch (r->op) {
        case VKW_REPLY_LONGLONG: ValkeyModule_ReplyWithLongLong(ctx, r->num); break;
        case VKW_REPLY_NULL: ValkeyModule_ReplyWithNull(ctx); break;
        case VKW_REPLY_BOOL: ValkeyModule_ReplyWithBool(ctx, r->arg); break;
        case VKW_REPLY_DOUBLE: {
            double d;
            memcpy(&d, &r->num, sizeof(d));
            ValkeyModule_ReplyWithDouble(ctx, d);
            break;
        }
        case VKW_REPLY_AGGREGATE: replyAggregate(ctx, r->arg, r->num); break;
        case VKW_REPLY_SET_LENGTH: replySetLength(ctx, r->arg, r->num); break;
        case VKW_REPLY_STRING: ValkeyModule_ReplyWithStringBuffer(ctx, str, r->len); break;
        case VKW_REPLY_SIMPLE_STRING: ValkeyModule_ReplyWithSimpleString(ctx, str); break;
        case VKW_REPLY_ERROR:
            if (r->arg == -1)
                ValkeyModule_ReplyWithError(ctx, str);
            else if (r->arg == -2)
                ValkeyModule_ReplyWithErrorFormat(ctx, "%s", str);
            else
                ValkeyModule_ReplyWithCustomErrorFormat(ctx, r->arg, "%s", str);
            break;
        case VKW_REPLY_BIGNUMBER: ValkeyModule_ReplyWithBigNumber(ctx, str, r->len); break;
        case VKW_REPLY_VERBATIM: {
            char ext[4];
            memcpy(ext, &r->arg, 4);
            ext[3] = '\0';
            ValkeyModule_ReplyWithVerbatimStringType(ctx, str, r->len, ext);
            break;
        }
        default: TRAP("reply_batch: bad record");
        }
        off += size;
    }
    LEAVE();
    return NULL;
}

IMPORT_FN(dbg_log) {
    ENTER();
    const char *p = A32(1) ? gp(A32(0), A32(1)) : "";
    if (!p) TRAP("dbg_log: bad pointer");
    ValkeyModule_ScriptingEngineDebuggerLog(ValkeyModule_CreateString(NULL, p, A32(1)), a[2].i32);
    LEAVE();
    return NULL;
}

IMPORT_FN(dbg_flush) {
    ENTER();
    ValkeyModule_ScriptingEngineDebuggerFlushLogs();
    LEAVE();
    return NULL;
}

IMPORT_FN(dbg_log_resp) {
    ENTER();
    const char *p = gstr(A32(0));
    if (!p) TRAP("dbg_log_resp: bad pointer");
    ValkeyModule_ScriptingEngineDebuggerLogRespReplyStr(p);
    LEAVE();
    return NULL;
}

IMPORT_FN(dbg_process) {
    ENTER();
    int disconnected = 0;
    ValkeyModuleString *err = NULL;
    /* Runs debugger commands, which call back into the guest through cur. */
    ValkeyModule_ScriptingEngineDebuggerProcessCommands(&disconnected, &err);
    int *dp = gp(A32(0), sizeof(int));
    uint32_t cap = A32(2);
    char *dst = gp(A32(1), cap);
    if (!dp || !dst) {
        if (err) ValkeyModule_FreeString(NULL, err);
        TRAP("dbg_process: bad pointer");
    }
    *dp = disconnected;
    if (err) {
        size_t len;
        const char *p = ValkeyModule_StringPtrLen(err, &len);
        memcpy(dst, p, len < cap ? len : cap);
        RET_I32(len);
        ValkeyModule_FreeString(NULL, err);
    } else {
        RET_I32(-1);
    }
    LEAVE();
    return NULL;
}

static const struct {
    const char *name;
    const char *sig; /* params>results; i=i32 I=i64 F=f64 */
    wasmtime_func_unchecked_callback_t cb;
} imports[] = {
#define IMP(name, sig) {#name, sig, imp_##name}
    IMP(log, "iiii>"),
    IMP(assert_fail, "iii>"),
    IMP(set_module_options, "ii>"),
    IMP(register_engine, "ii>i"),
    IMP(unregister_engine, "ii>i"),
    IMP(call, "iiiii>i"),
    IMP(reply_type, "i>i"),
    IMP(reply_length, "i>i"),
    IMP(reply_element, "ii>i"),
    IMP(reply_string, "iii>i"),
    IMP(reply_free, "i>"),
    IMP(call_argv, "iiiii>"),
    IMP(server_info, "ii>i"),
    IMP(server_info_field, "iiii>i"),
    IMP(server_info_free, "ii>"),
    IMP(selected_db, "i>i"),
    IMP(current_user_name, "iii>i"),
    IMP(user_from_name, "ii>i"),
    IMP(free_user, "i>i"),
    IMP(acl_check, "iiii>i"),
    IMP(exec_state, "i>i"),
    IMP(reply_error, "iiii>i"),
    IMP(reply_simple_string, "iii>i"),
    IMP(reply_string_buffer, "iii>i"),
    IMP(reply_bignumber, "iii>i"),
    IMP(reply_verbatim, "iiii>i"),
    IMP(reply_batch, "iii>"),
    IMP(dbg_log, "iii>"),
    IMP(dbg_flush, ">"),
    IMP(dbg_log_resp, "i>"),
    IMP(dbg_process, "iii>i"),
#undef IMP
};

static wasm_valtype_vec_t sigTypes(const char *s, size_t n) {
    wasm_valtype_vec_t v;
    wasm_valtype_vec_new_uninitialized(&v, n);
    for (size_t i = 0; i < n; i++) {
        wasm_valkind_t k = s[i] == 'I' ? WASM_I64 : s[i] == 'F' ? WASM_F64
                                                                : WASM_I32;
        v.data[i] = wasm_valtype_new(k);
    }
    return v;
}

static wasm_functype_t *functypeFromSig(const char *sig) {
    const char *gt = strchr(sig, '>');
    wasm_valtype_vec_t params = sigTypes(sig, gt - sig);
    wasm_valtype_vec_t results = sigTypes(gt + 1, strlen(gt + 1));
    return wasm_functype_new(&params, &results);
}

/* ------------------------------------------------------------------------- */
/* Engine callbacks                                                          */
/* ------------------------------------------------------------------------- */

/* Host wrapper for a compiled function; name/desc are host strings for the
 * core, function points to the guest's own compiled function struct. */
typedef struct {
    uint32_t guest_cf;
} hostFunction;

/* free_function and the lazy env reset callback run on a lazyfree thread
 * for FUNCTION FLUSH ASYNC / SCRIPT FLUSH ASYNC. The store is single
 * threaded, so that work is queued in order and done by the main thread the
 * next time it enters the engine. Keeping the order matters: the old Lua
 * state must outlive the frees of the functions compiled in it, exactly as
 * with the native engine. */
typedef struct {
    int kind; /* 0: free function, 1: run lazy reset callback */
    int type;
    uint32_t ptr;
} deferredItem;

static pthread_mutex_t deferred_lock = PTHREAD_MUTEX_INITIALIZER;
static deferredItem *deferred = NULL;
static size_t deferred_len = 0, deferred_cap = 0;
static volatile int deferred_pending = 0;

static void deferWork(int kind, int type, uint32_t ptr) {
    pthread_mutex_lock(&deferred_lock);
    if (deferred_len == deferred_cap) {
        deferred_cap = deferred_cap ? deferred_cap * 2 : 64;
        deferred = realloc(deferred, deferred_cap * sizeof(*deferred));
    }
    deferred[deferred_len++] = (deferredItem){kind, type, ptr};
    deferred_pending = 1;
    pthread_mutex_unlock(&deferred_lock);
}

static void freeGuestFunction(uint32_t ctx_h, int type, uint32_t cf) {
    wasmtime_val_raw_t a[3] = {{.i32 = ctx_h}, {.i32 = type}, {.i32 = cf}};
    gcall(EX_FREE_FUNCTION, a, 3);
}

static void drainDeferred(void) {
    if (!deferred_pending) return;
    pthread_mutex_lock(&deferred_lock);
    for (size_t i = 0; i < deferred_len; i++) {
        if (deferred[i].kind == 0) {
            freeGuestFunction(0, deferred[i].type, deferred[i].ptr);
        } else {
            wasmtime_val_raw_t a[1] = {{.i32 = deferred[i].ptr}};
            gcall(EX_RUN_LAZY_RESET, a, 1);
        }
    }
    deferred_len = 0;
    deferred_pending = 0;
    pthread_mutex_unlock(&deferred_lock);
}

static void lazyResetCallback(void *context) {
    deferWork(1, 0, (uint32_t)(uintptr_t)context);
}

#define ENGINE_ENTER(ctx) \
    drainDeferred();      \
    uint32_t ctx_h = hput(ctx)
#define ENGINE_LEAVE() hdel(ctx_h)

static ValkeyModuleScriptingEngineCompiledFunction **wasmCompileCode(ValkeyModuleCtx *module_ctx,
                                                                     ValkeyModuleScriptingEngineCtx *engine_ctx,
                                                                     ValkeyModuleScriptingEngineSubsystemType type,
                                                                     const char *code,
                                                                     size_t code_len,
                                                                     size_t timeout,
                                                                     size_t *out_num_compiled_functions,
                                                                     ValkeyModuleString **err) {
    (void)engine_ctx;
    *out_num_compiled_functions = 0;
    if (poisoned) {
        *err = ValkeyModule_CreateString(NULL, "luawasm engine is unavailable after a guest trap", 48);
        return NULL;
    }
    ENGINE_ENTER(module_ctx);
    ValkeyModuleScriptingEngineCompiledFunction **result = NULL;

    /* Layout in scratch: [out_n u32][err u32][code bytes] */
    uint32_t block = gscratch(0, 8 + code_len + 1);
    uint8_t *b = block ? gp(block, 8 + code_len + 1) : NULL;
    if (!b) goto fail;
    memset(b, 0, 8);
    memcpy(b + 8, code, code_len);
    b[8 + code_len] = '\0';

    wasmtime_val_raw_t a[7] = {{.i32 = ctx_h}, {.i32 = type}, {.i32 = block + 8}, {.i32 = code_len}, {.i32 = timeout}, {.i32 = block}, {.i32 = block + 4}};
    if (gcall(EX_COMPILE, a, 7)) goto fail;
    uint32_t arr = a[0].i32;
    uint32_t *outs = gp(block, 8);
    if (!outs) goto fail;
    uint32_t n = outs[0], gerr = outs[1];

    if (gerr) {
        *err = gstringToHost(gerr);
        wasmtime_val_raw_t f[1] = {{.i32 = gerr}};
        gcall(EX_FREE_STRING, f, 1);
    }
    if (arr) {
        /* A non-NULL array with zero functions is meaningful to the core
         * ("No functions registered"), so keep it non-NULL. */
        uint32_t *cfs = gp(arr, (uint64_t)n * sizeof(uint32_t));
        if (!cfs) goto fail;
        result = ValkeyModule_Calloc(n ? n : 1, sizeof(*result));
        for (uint32_t i = 0; i < n; i++) {
            cfs = gp(arr, (uint64_t)n * sizeof(uint32_t));
            vkwCompiledFunction *gcf = gp(cfs[i], sizeof(*gcf));
            if (!gcf) goto fail;
            vkwCompiledFunction g = *gcf;
            ValkeyModuleScriptingEngineCompiledFunction *hcf = ValkeyModule_Calloc(1, sizeof(*hcf));
            hostFunction *hf = ValkeyModule_Alloc(sizeof(*hf));
            hf->guest_cf = cfs[i];
            hcf->version = g.version;
            hcf->name = g.name ? gstringToHost(g.name) : NULL;
            hcf->desc = g.desc ? gstringToHost(g.desc) : NULL;
            hcf->function = hf;
            hcf->f_flags = g.f_flags;
            result[i] = hcf;
        }
        *out_num_compiled_functions = n;
    }
    gfree(arr);
    ENGINE_LEAVE();
    return result;

fail:
    /* Leaks whatever the guest allocated; the engine is poisoned or the
     * guest returned garbage, either way it is not trusted any more. */
    poisoned = 1;
    ValkeyModule_Free(result);
    *out_num_compiled_functions = 0;
    if (!*err) *err = ValkeyModule_CreateString(NULL, "luawasm guest failure", 21);
    ENGINE_LEAVE();
    return NULL;
}

static void wasmFreeFunction(ValkeyModuleCtx *module_ctx,
                             ValkeyModuleScriptingEngineCtx *engine_ctx,
                             ValkeyModuleScriptingEngineSubsystemType type,
                             ValkeyModuleScriptingEngineCompiledFunction *cf) {
    (void)engine_ctx;
    hostFunction *hf = cf->function;
    if (!pthread_equal(pthread_self(), main_thread)) {
        deferWork(0, type, hf->guest_cf);
    } else {
        ENGINE_ENTER(module_ctx);
        freeGuestFunction(ctx_h, type, hf->guest_cf);
        ENGINE_LEAVE();
    }
    if (cf->name) ValkeyModule_FreeString(NULL, cf->name);
    if (cf->desc) ValkeyModule_FreeString(NULL, cf->desc);
    ValkeyModule_Free(hf);
    ValkeyModule_Free(cf);
}

static void wasmCallFunction(ValkeyModuleCtx *module_ctx,
                             ValkeyModuleScriptingEngineCtx *engine_ctx,
                             ValkeyModuleScriptingEngineServerRuntimeCtx *server_ctx,
                             ValkeyModuleScriptingEngineCompiledFunction *cf,
                             ValkeyModuleScriptingEngineSubsystemType type,
                             ValkeyModuleString **keys,
                             size_t nkeys,
                             ValkeyModuleString **args,
                             size_t nargs) {
    (void)engine_ctx;
    if (poisoned) {
        ValkeyModule_ReplyWithError(module_ctx, "ERR luawasm engine is unavailable after a guest trap");
        return;
    }
    ENGINE_ENTER(module_ctx);
    uint32_t run_h = hput(server_ctx);
    hostFunction *hf = cf->function;

    ValkeyModuleString *stackv[32];
    ValkeyModuleString **all = nkeys + nargs <= 32 ? stackv : ValkeyModule_Alloc(sizeof(*all) * (nkeys + nargs));
    memcpy(all, keys, nkeys * sizeof(*all));
    memcpy(all + nkeys, args, nargs * sizeof(*all));
    uint32_t block = marshalStrings(0, all, nkeys + nargs);
    if (all != stackv) ValkeyModule_Free(all);

    if (!block && !poisoned) poisoned = 1;
    if (!poisoned) {
        wasmtime_val_raw_t a[7] = {{.i32 = ctx_h}, {.i32 = run_h}, {.i32 = hf->guest_cf}, {.i32 = type}, {.i32 = block}, {.i32 = nkeys}, {.i32 = nargs}};
        gcall(EX_CALL, a, 7);
    }
    /* After a trap mid-reply the client may have a partial reply; this at
     * least terminates it with an error. */
    if (poisoned) ValkeyModule_ReplyWithError(module_ctx, "ERR luawasm guest trapped, see server log");
    hdel(run_h);
    ENGINE_LEAVE();
}

static size_t wasmFunctionMemoryOverhead(ValkeyModuleCtx *module_ctx, ValkeyModuleScriptingEngineCompiledFunction *cf) {
    hostFunction *hf = cf->function;
    size_t host = ValkeyModule_MallocSize(cf) + ValkeyModule_MallocSize(hf) +
                  (cf->name ? ValkeyModule_MallocSize(cf->name) : 0) +
                  (cf->desc ? ValkeyModule_MallocSize(cf->desc) : 0);
    if (poisoned) return host;
    ENGINE_ENTER(module_ctx);
    wasmtime_val_raw_t a[2] = {{.i32 = ctx_h}, {.i32 = hf->guest_cf}};
    size_t guest = gcall(EX_FUNCTION_OVERHEAD, a, 2) ? 0 : (uint32_t)a[0].i32;
    ENGINE_LEAVE();
    return host + guest;
}

static ValkeyModuleScriptingEngineCallableLazyEnvReset *wasmResetEnv(ValkeyModuleCtx *module_ctx,
                                                                     ValkeyModuleScriptingEngineCtx *engine_ctx,
                                                                     ValkeyModuleScriptingEngineSubsystemType type,
                                                                     int async) {
    (void)engine_ctx;
    ValkeyModuleScriptingEngineCallableLazyEnvReset *callback = NULL;
    ENGINE_ENTER(module_ctx);
    wasmtime_val_raw_t a[3] = {{.i32 = ctx_h}, {.i32 = type}, {.i32 = async}};
    if (!gcall(EX_RESET_ENV, a, 3) && a[0].i32) {
        /* The core calls this on a lazyfree thread; it only queues the guest
         * callback for the main thread. */
        callback = ValkeyModule_Calloc(1, sizeof(*callback));
        callback->context = (void *)(uintptr_t)(uint32_t)a[0].i32;
        callback->engineLazyEnvResetCallback = lazyResetCallback;
    }
    ENGINE_LEAVE();
    return callback;
}

static ValkeyModuleScriptingEngineMemoryInfo wasmGetMemoryInfo(ValkeyModuleCtx *module_ctx,
                                                               ValkeyModuleScriptingEngineCtx *engine_ctx,
                                                               ValkeyModuleScriptingEngineSubsystemType type) {
    (void)engine_ctx;
    ValkeyModuleScriptingEngineMemoryInfo mi = {.version = VALKEYMODULE_SCRIPTING_ENGINE_ABI_MEMORY_INFO_VERSION};
    if (poisoned) return mi;
    ENGINE_ENTER(module_ctx);
    uint32_t out = gscratch(1, sizeof(vkwMemoryInfo));
    if (out) {
        wasmtime_val_raw_t a[3] = {{.i32 = ctx_h}, {.i32 = type}, {.i32 = out}};
        if (!gcall(EX_MEMORY_INFO, a, 3)) {
            vkwMemoryInfo *g = gp(out, sizeof(*g));
            if (g) {
                mi.used_memory = g->used_memory;
                mi.engine_memory_overhead = g->engine_memory_overhead;
            }
        }
    }
    ENGINE_LEAVE();
    return mi;
}

/* Debugger: the guest's command table is copied to host memory once, with
 * every handler routed through dbgHandler(). */
typedef struct {
    uint32_t handler;
    uint32_t context;
} dbgCmdCtx;

static ValkeyModuleScriptingEngineDebuggerCommand *dbg_cmds = NULL;
static size_t dbg_cmds_len = 0;

static int dbgHandler(ValkeyModuleString **argv, size_t argc, void *context) {
    dbgCmdCtx *c = context;
    if (poisoned) return 0;
    uint32_t block = marshalStrings(1, argv, argc);
    if (!block && argc) return 0;
    wasmtime_val_raw_t a[4] = {{.i32 = c->handler}, {.i32 = block}, {.i32 = argc}, {.i32 = c->context}};
    if (gcall(EX_DBG_CMD, a, 4)) return 0;
    return a[0].i32;
}

static char *gdupstr(uint32_t p) {
    const char *s = p ? gstr(p) : NULL;
    return s ? strdup(s) : NULL;
}

static int copyDebuggerCommands(uint32_t arr, uint32_t len) {
    if (dbg_cmds) return 0;
    vkwDebuggerCommand *g = gp(arr, (uint64_t)len * sizeof(*g));
    if (!g) return -1;
    dbg_cmds = calloc(len, sizeof(*dbg_cmds));
    for (uint32_t i = 0; i < len; i++) {
        g = gp(arr, (uint64_t)len * sizeof(*g));
        vkwDebuggerCommand gc = g[i];
        ValkeyModuleScriptingEngineDebuggerCommandParam *params = NULL;
        if (gc.params_len) {
            vkwDebuggerParam *gpar = gp(gc.params, (uint64_t)gc.params_len * sizeof(*gpar));
            if (!gpar) return -1;
            params = calloc(gc.params_len, sizeof(*params));
            for (uint32_t j = 0; j < gc.params_len; j++) {
                gpar = gp(gc.params, (uint64_t)gc.params_len * sizeof(*gpar));
                vkwDebuggerParam p = gpar[j];
                params[j].name = gdupstr(p.name);
                params[j].optional = p.optional;
                params[j].variadic = p.variadic;
            }
        }
        dbgCmdCtx *c = malloc(sizeof(*c));
        c->handler = gc.handler;
        c->context = gc.context;
        ValkeyModuleScriptingEngineDebuggerCommand hc = {
            .version = gc.version,
            .name = gdupstr(gc.name),
            .prefix_len = gc.prefix_len,
            .params = params,
            .params_len = gc.params_len,
            .desc = gdupstr(gc.desc),
            .invisible = gc.invisible,
            .handler = dbgHandler,
            .context = c,
        };
        memcpy(&dbg_cmds[i], &hc, sizeof(hc));
    }
    dbg_cmds_len = len;
    return 0;
}

static ValkeyModuleScriptingEngineDebuggerEnableRet wasmDebuggerEnable(ValkeyModuleCtx *module_ctx,
                                                                       ValkeyModuleScriptingEngineCtx *engine_ctx,
                                                                       ValkeyModuleScriptingEngineSubsystemType type,
                                                                       const ValkeyModuleScriptingEngineDebuggerCommand **commands,
                                                                       size_t *commands_len) {
    (void)engine_ctx;
    if (poisoned) return VMSE_DEBUG_NOT_SUPPORTED;
    ENGINE_ENTER(module_ctx);
    int ret = VMSE_DEBUG_NOT_SUPPORTED;
    uint32_t out = gscratch(1, 8);
    if (out) {
        wasmtime_val_raw_t a[4] = {{.i32 = ctx_h}, {.i32 = type}, {.i32 = out}, {.i32 = out + 4}};
        if (!gcall(EX_DBG_ENABLE, a, 4)) {
            ret = a[0].i32;
            uint32_t *o = gp(out, 8);
            if (ret == VMSE_DEBUG_ENABLED && (!o || copyDebuggerCommands(o[0], o[1]))) ret = VMSE_DEBUG_NOT_SUPPORTED;
        }
    }
    if (ret == VMSE_DEBUG_ENABLED) {
        *commands = dbg_cmds;
        *commands_len = dbg_cmds_len;
    }
    ENGINE_LEAVE();
    return ret;
}

static void wasmDebuggerSimple(int ex, ValkeyModuleCtx *module_ctx, ValkeyModuleScriptingEngineSubsystemType type) {
    ENGINE_ENTER(module_ctx);
    wasmtime_val_raw_t a[2] = {{.i32 = ctx_h}, {.i32 = type}};
    gcall(ex, a, 2);
    ENGINE_LEAVE();
}

static void wasmDebuggerDisable(ValkeyModuleCtx *module_ctx,
                                ValkeyModuleScriptingEngineCtx *engine_ctx,
                                ValkeyModuleScriptingEngineSubsystemType type) {
    (void)engine_ctx;
    wasmDebuggerSimple(EX_DBG_DISABLE, module_ctx, type);
}

static void wasmDebuggerEnd(ValkeyModuleCtx *module_ctx,
                            ValkeyModuleScriptingEngineCtx *engine_ctx,
                            ValkeyModuleScriptingEngineSubsystemType type) {
    (void)engine_ctx;
    wasmDebuggerSimple(EX_DBG_END, module_ctx, type);
}

static void wasmDebuggerStart(ValkeyModuleCtx *module_ctx,
                              ValkeyModuleScriptingEngineCtx *engine_ctx,
                              ValkeyModuleScriptingEngineSubsystemType type,
                              ValkeyModuleString *source) {
    (void)engine_ctx;
    ENGINE_ENTER(module_ctx);
    uint32_t block = marshalStrings(1, &source, 1);
    if (block) {
        uint32_t *argv = gp(block, 4);
        wasmtime_val_raw_t a[3] = {{.i32 = ctx_h}, {.i32 = type}, {.i32 = argv ? argv[0] : 0}};
        gcall(EX_DBG_START, a, 3);
    }
    ENGINE_LEAVE();
}

static ValkeyModuleScriptingEngineMethods host_methods = {
    .version = VALKEYMODULE_SCRIPTING_ENGINE_ABI_VERSION,
    .compile_code = wasmCompileCode,
    .free_function = wasmFreeFunction,
    .call_function = wasmCallFunction,
    .get_function_memory_overhead = wasmFunctionMemoryOverhead,
    .reset_env = wasmResetEnv,
    .get_memory_info = wasmGetMemoryInfo,
    .debugger_enable = wasmDebuggerEnable,
    .debugger_disable = wasmDebuggerDisable,
    .debugger_start = wasmDebuggerStart,
    .debugger_end = wasmDebuggerEnd,
};

/* ------------------------------------------------------------------------- */
/* Module load                                                               */
/* ------------------------------------------------------------------------- */

static void destroyRuntime(void) {
    if (wt_store) wasmtime_store_delete(wt_store);
    if (wt_linker) wasmtime_linker_delete(wt_linker);
    if (wt_module) wasmtime_module_delete(wt_module);
    if (wt_engine) wasm_engine_delete(wt_engine);
    wt_store = NULL;
    wt_linker = NULL;
    wt_module = NULL;
    wt_engine = NULL;
    cur = NULL;
}

static int createRuntime(ValkeyModuleCtx *ctx, int64_t max_memory, int signals_based_traps, int perfmap) {
    wasmtime_error_t *err = NULL;
    wasm_trap_t *trap = NULL;

    wasm_config_t *cfg = luawasmConfig(signals_based_traps);
    if (perfmap) wasmtime_config_profiler_set(cfg, WASMTIME_PROFILING_STRATEGY_PERFMAP);
    wt_engine = wasm_engine_new_with_config(cfg);
    if (!wt_engine) {
        ValkeyModule_Log(ctx, "warning", "luawasm: failed to create wasmtime engine");
        return -1;
    }

    /* The build precompiles the guest for this host with the default
     * configuration. wasmtime refuses the artifact if the configuration or
     * the CPU features differ; then the guest is compiled here instead. */
    err = wasmtime_module_deserialize(wt_engine, luawasm_cwasm_start, luawasm_cwasm_end - luawasm_cwasm_start,
                                      &wt_module);
    if (err) {
        wasm_byte_vec_t msg = {0};
        wasmtime_error_message(err, &msg);
        wasmtime_error_delete(err);
        ValkeyModule_Log(ctx, "notice", "luawasm: not using the precompiled guest (%.*s), compiling it",
                         (int)msg.size, msg.data);
        wasm_byte_vec_delete(&msg);
        err = wasmtime_module_new(wt_engine, luawasm_guest_start, luawasm_guest_end - luawasm_guest_start, &wt_module);
        if (err) {
            logError("compile guest", err, NULL);
            return -1;
        }
    }
    /* wasmtime copied what it needs; drop the embedded images' pages from RSS. */
    uintptr_t pg = (uintptr_t)sysconf(_SC_PAGESIZE);
    uintptr_t from = ((uintptr_t)luawasm_guest_start + pg - 1) & ~(pg - 1);
    uintptr_t to = (uintptr_t)luawasm_cwasm_end & ~(pg - 1);
    if (to > from) madvise((void *)from, to - from, MADV_DONTNEED);

    wt_linker = wasmtime_linker_new(wt_engine);
    err = wasmtime_linker_define_wasi(wt_linker);
    if (err) {
        logError("define wasi", err, NULL);
        return -1;
    }
    for (size_t i = 0; i < sizeof(imports) / sizeof(imports[0]); i++) {
        wasm_functype_t *ty = functypeFromSig(imports[i].sig);
        err = wasmtime_linker_define_func_unchecked(wt_linker, VKW_IMPORT_MODULE, strlen(VKW_IMPORT_MODULE),
                                                    imports[i].name, strlen(imports[i].name), ty, imports[i].cb,
                                                    NULL, NULL);
        wasm_functype_delete(ty);
        if (err) {
            logError(imports[i].name, err, NULL);
            return -1;
        }
    }

    wt_store = wasmtime_store_new(wt_engine, NULL, NULL);
    cur = wasmtime_store_context(wt_store);
    wasmtime_store_limiter(wt_store, max_memory > 0 ? max_memory : -1, -1, -1, -1, -1);

    /* WASI with no preopened directories, no environment and no arguments.
     * Only stderr is inherited, for Lua's own panic messages. */
    wasi_config_t *wasi = wasi_config_new();
    wasi_config_inherit_stderr(wasi);
    err = wasmtime_context_set_wasi(cur, wasi);
    if (err) {
        logError("set wasi", err, NULL);
        return -1;
    }

    err = wasmtime_linker_instantiate(wt_linker, cur, wt_module, &wt_instance, &trap);
    if (err || trap) {
        logError("instantiate guest", err, trap);
        return -1;
    }

    wasmtime_extern_t ex;
    if (!wasmtime_instance_export_get(cur, &wt_instance, "memory", 6, &ex) || ex.kind != WASMTIME_EXTERN_MEMORY) {
        ValkeyModule_Log(ctx, "warning", "luawasm: guest has no memory export");
        return -1;
    }
    wt_memory = ex.of.memory;
    memRefresh();
    for (int i = 0; i < EX_COUNT; i++) {
        if (!wasmtime_instance_export_get(cur, &wt_instance, export_names[i], strlen(export_names[i]), &ex) ||
            ex.kind != WASMTIME_EXTERN_FUNC) {
            ValkeyModule_Log(ctx, "warning", "luawasm: guest is missing export %s", export_names[i]);
            return -1;
        }
        exports[i] = ex.of.func;
    }

    /* Reactor modules run their static constructors from _initialize. */
    if (wasmtime_instance_export_get(cur, &wt_instance, "_initialize", 11, &ex) && ex.kind == WASMTIME_EXTERN_FUNC) {
        err = wasmtime_func_call(cur, &ex.of.func, NULL, 0, NULL, 0, &trap);
        if (err || trap) {
            logError("_initialize", err, trap);
            return -1;
        }
    }
    return 0;
}

/* INFO lua: whether the guest is still usable and how much linear memory it
 * holds. Linear memory never shrinks, unlike the Lua heap the engine reports
 * as used_memory_vm_eval/functions. */
static void infoFunc(ValkeyModuleInfoCtx *ctx, int for_crash_report) {
    ValkeyModule_InfoAddSection(ctx, "");
    ValkeyModule_InfoAddFieldLongLong(ctx, "poisoned", poisoned);
    if (!for_crash_report && wt_store) {
        ValkeyModule_InfoAddFieldULongLong(ctx, "linear_memory_bytes",
                                           wasmtime_memory_data_size(wasmtime_store_context(wt_store), &wt_memory));
    }
}

int ValkeyModule_OnLoad(ValkeyModuleCtx *ctx, ValkeyModuleString **argv, int argc) {
    if (ValkeyModule_Init(ctx, "lua", 1, VALKEYMODULE_APIVER_1) == VALKEYMODULE_ERR) return VALKEYMODULE_ERR;

    long long max_memory_mb = 0;
    int signals_based_traps = 1;
    int perfmap = 0;
    for (int i = 0; i + 1 < argc; i += 2) {
        const char *k = ValkeyModule_StringPtrLen(argv[i], NULL);
        const char *v = ValkeyModule_StringPtrLen(argv[i + 1], NULL);
        if (!strcasecmp(k, "max-memory-mb")) {
            if (ValkeyModule_StringToLongLong(argv[i + 1], &max_memory_mb) != VALKEYMODULE_OK || max_memory_mb < 0) {
                ValkeyModule_Log(ctx, "warning", "luawasm: invalid max-memory-mb '%s'", v);
                return VALKEYMODULE_ERR;
            }
        } else if (!strcasecmp(k, "signals-based-traps")) {
            signals_based_traps = !strcasecmp(v, "yes");
        } else if (!strcasecmp(k, "perfmap")) {
            perfmap = !strcasecmp(v, "yes");
        } else {
            ValkeyModule_Log(ctx, "warning", "luawasm: unknown argument '%s'", k);
            return VALKEYMODULE_ERR;
        }
    }

    main_thread = pthread_self();
    if (createRuntime(ctx, max_memory_mb * 1024 * 1024, signals_based_traps, perfmap)) {
        destroyRuntime();
        return VALKEYMODULE_ERR;
    }

    /* The guest runs the Lua module's own OnLoad, which registers the engine
     * through the register_engine import. */
    uint32_t h = hput(ctx);
    wasmtime_val_raw_t a[1] = {{.i32 = h}};
    int rc = gcall(EX_ONLOAD, a, 1) ? VALKEYMODULE_ERR : a[0].i32;
    hdel(h);
    if (rc != VALKEYMODULE_OK) {
        ValkeyModule_Log(ctx, "warning", "luawasm: guest OnLoad failed");
        destroyRuntime();
        return VALKEYMODULE_ERR;
    }
    ValkeyModule_RegisterInfoFunc(ctx, infoFunc);
    return VALKEYMODULE_OK;
}

int ValkeyModule_OnUnload(ValkeyModuleCtx *ctx) {
    uint32_t h = hput(ctx);
    wasmtime_val_raw_t a[1] = {{.i32 = h}};
    int rc = gcall(EX_ONUNLOAD, a, 1) ? VALKEYMODULE_ERR : a[0].i32;
    hdel(h);
    if (rc != VALKEYMODULE_OK) return VALKEYMODULE_ERR;
    destroyRuntime();
    return VALKEYMODULE_OK;
}
