/*
 * Copyright (c) Valkey Contributors
 * All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Boundary ABI shared by the WASM guest (guest/, compiled for wasm32-wasip1)
 * and the native host module (host/luawasm.c).
 *
 * Every value that crosses the boundary is an i32, i64 or f64. Guest pointers
 * are 32-bit offsets into the guest's linear memory. Host objects (contexts,
 * users, call replies, server info) are never exposed to the guest; the guest
 * only sees 32-bit handles from a host-side table. Handle 0 is NULL.
 *
 * The structs below are the guest's in-memory layout. The host reads and
 * writes them through bounds-checked pointers into linear memory.
 */

#ifndef LUAWASM_ABI_H
#define LUAWASM_ABI_H

#include <stdint.h>

#define VKW_IMPORT_MODULE "valkey"

/* Guest layout of ValkeyModuleString. The guest owns these; the host only
 * reads ptr/len when a string is passed to it, and builds borrowed ones in the
 * argument block of a call. ptr[len] is always '\0'. */
typedef struct vkwString {
    uint32_t ptr;
    uint32_t len;
    uint32_t cap;
    uint32_t flags; /* VKW_STR_* */
} vkwString;

#define VKW_STR_BORROWED (1u << 0) /* Points into a host-written block; FreeString is a no-op. */
#define VKW_STR_INLINE (1u << 1)   /* Guest only: ptr is the same allocation as the struct. */

/* Out-parameter of the call_argv import. The guest fills buf/cap with a
 * scratch buffer; if the reply does not fit, the host allocates a new buffer
 * with the guest's exported malloc and sets buf/allocated. */
typedef struct vkwCallResult {
    uint32_t buf;
    uint32_t cap;
    uint32_t len;
    uint32_t allocated;
    int32_t dispatch_errno; /* VKW_ERRNO_* seen by reply handlers */
    int32_t final_errno;    /* VKW_ERRNO_* after CallArgv returned */
    int32_t ret;            /* CallArgv return value */
} vkwCallResult;

/* One record of a reply_batch buffer: a ValkeyModule_ReplyWith* or
 * ReplySet*Length call. String records are followed by len bytes and a NUL,
 * padded to 8 bytes. */
typedef struct vkwReplyOp {
    uint32_t op;  /* VKW_REPLY_* */
    int32_t arg;  /* aggregate kind, bool value, error mode or verbatim format */
    int64_t num;  /* integer, double bits or aggregate length */
    uint32_t len; /* string length */
    uint32_t pad;
} vkwReplyOp;

#define VKW_REPLY_OP_SIZE(strlen) (sizeof(vkwReplyOp) + (((strlen) + 8) & ~(size_t)7))

enum {
    VKW_REPLY_LONGLONG = 1,
    VKW_REPLY_NULL,
    VKW_REPLY_BOOL,
    VKW_REPLY_DOUBLE,
    VKW_REPLY_AGGREGATE,  /* arg: 0 array, 1 map, 2 set */
    VKW_REPLY_SET_LENGTH, /* arg as above */
    VKW_REPLY_STRING,
    VKW_REPLY_SIMPLE_STRING,
    VKW_REPLY_ERROR, /* arg: -1 ReplyWithError, -2 ReplyWithErrorFormat, 0/1 custom */
    VKW_REPLY_BIGNUMBER,
    VKW_REPLY_VERBATIM, /* arg: the 3 format bytes and a NUL */
};

/* Guest layout of ValkeyModuleScriptingEngineCompiledFunction (wasm32). */
typedef struct vkwCompiledFunction {
    uint64_t version;
    uint32_t name; /* vkwString* */
    uint32_t function;
    uint32_t desc; /* vkwString* */
    uint32_t pad;
    uint64_t f_flags;
} vkwCompiledFunction;

/* Guest layout of ValkeyModuleScriptingEngineDebuggerCommandParam (wasm32). */
typedef struct vkwDebuggerParam {
    uint32_t name;
    int32_t optional;
    int32_t variadic;
} vkwDebuggerParam;

/* Guest layout of ValkeyModuleScriptingEngineDebuggerCommand (wasm32). */
typedef struct vkwDebuggerCommand {
    uint64_t version;
    uint32_t name;
    uint32_t prefix_len;
    uint32_t params;
    uint32_t params_len;
    uint32_t desc;
    int32_t invisible;
    uint32_t handler; /* guest function table index */
    uint32_t context;
} vkwDebuggerCommand;

typedef struct vkwMemoryInfo {
    uint32_t used_memory;
    uint32_t engine_memory_overhead;
} vkwMemoryInfo;

/* errno values cross the boundary as these codes because the host (Linux) and
 * the guest (WASI libc) number errno differently. */
enum {
    VKW_ERRNO_NONE = 0,
    VKW_ERRNO_EAGAIN,
    VKW_ERRNO_EBADF,
    VKW_ERRNO_EINVAL,
    VKW_ERRNO_ENOENT,
    VKW_ERRNO_EPERM,
    VKW_ERRNO_EROFS,
    VKW_ERRNO_ENETDOWN,
    VKW_ERRNO_ENOTSUP,
    VKW_ERRNO_EACCES,
    VKW_ERRNO_ENOSPC,
    VKW_ERRNO_ESPIPE,
    VKW_ERRNO_OTHER,
};

#endif /* LUAWASM_ABI_H */
