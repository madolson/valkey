/*
 * Copyright (c) Valkey Contributors
 * All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Guest side of the Valkey module API, compiled to wasm32-wasip1 together with
 * the unmodified Lua engine module sources in src/modules/lua and Lua 5.1
 * (deps/lua).
 *
 * The Lua module calls the ValkeyModule_* function pointers exactly as it does
 * natively. ValkeyModule_Init() binds them through guestGetApi() below, so each
 * call lands either in pure guest code (allocation, strings) or in a thin
 * wrapper around a host import (anything touching the server).
 *
 * Opaque server objects (ValkeyModuleCtx, the runtime ctx, users) are host
 * handles cast to pointers. ValkeyModuleString is a guest-owned struct (see
 * vkwString in abi.h), so building and reading strings never leaves the guest.
 */

#include "../../../valkeymodule.h"
#include "../abi.h"
#include "engine_structs.h"

#include <errno.h>
#include <limits.h>
#include <malloc.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define IMPORT(name) __attribute__((import_module(VKW_IMPORT_MODULE), import_name(#name)))
#define EXPORT(name) __attribute__((export_name(#name)))

typedef uint32_t h32; /* host handle */
typedef uint32_t gptr;

/* ------------------------------------------------------------------------- */
/* Host imports                                                              */
/* ------------------------------------------------------------------------- */

IMPORT(log)
void host_log(h32 ctx, const char *level, const char *msg, size_t len);
IMPORT(assert_fail)
void host_assert_fail(const char *estr, const char *file, int line);
IMPORT(set_module_options)
void host_set_module_options(h32 ctx, int opts);
IMPORT(register_engine)
int host_register_engine(h32 ctx, const char *name);
IMPORT(unregister_engine)
int host_unregister_engine(h32 ctx, const char *name);
IMPORT(call)
h32 host_call(h32 ctx, const char *cmd, const char *flags, ValkeyModuleString **argv, int argc);
IMPORT(reply_type)
int host_reply_type(h32 r);
IMPORT(reply_length)
size_t host_reply_length(h32 r);
IMPORT(reply_element)
h32 host_reply_element(h32 r, size_t idx);
IMPORT(reply_string)
size_t host_reply_string(h32 r, char *dst, size_t cap);
IMPORT(reply_free)
void host_reply_free(h32 r);
IMPORT(call_argv)
void host_call_argv(h32 ctx, ValkeyModuleString **argv, int argc, int flags, vkwCallResult *res);
IMPORT(server_info)
h32 host_server_info(h32 ctx, const char *section);
IMPORT(server_info_field)
int host_server_info_field(h32 h, const char *field, char *dst, size_t cap);
IMPORT(server_info_free)
void host_server_info_free(h32 ctx, h32 h);
IMPORT(selected_db)
int host_selected_db(h32 ctx);
IMPORT(current_user_name)
size_t host_current_user_name(h32 ctx, char *dst, size_t cap);
IMPORT(user_from_name)
h32 host_user_from_name(const char *name, size_t len);
IMPORT(free_user)
int host_free_user(h32 u);
IMPORT(acl_check)
int host_acl_check(h32 u, ValkeyModuleString **argv, int argc, int dbid);
IMPORT(exec_state)
int host_exec_state(h32 run_ctx);
IMPORT(reply_error)
int host_reply_error(h32 ctx, int update_stats, const char *msg, size_t len);
IMPORT(reply_simple_string)
int host_reply_simple_string(h32 ctx, const char *msg, size_t len);
IMPORT(reply_string_buffer)
int host_reply_string_buffer(h32 ctx, const char *buf, size_t len);
IMPORT(reply_bignumber)
int host_reply_bignumber(h32 ctx, const char *buf, size_t len);
IMPORT(reply_verbatim)
int host_reply_verbatim(h32 ctx, const char *buf, size_t len, const char *ext);
IMPORT(reply_batch)
void host_reply_batch(h32 ctx, const void *buf, size_t len);
IMPORT(dbg_log)
void host_dbg_log(const char *msg, size_t len, int truncate);
IMPORT(dbg_flush)
void host_dbg_flush(void);
IMPORT(dbg_log_resp)
void host_dbg_log_resp(const char *reply);
IMPORT(dbg_process)
int host_dbg_process(int *client_disconnected, char *errdst, size_t errcap);

static void replyFlush(void);

/* ------------------------------------------------------------------------- */
/* Contexts                                                                  */
/* ------------------------------------------------------------------------- */

/* ValkeyModule_Init() reads the GetApi pointer from ((void **)ctx)[0], so the
 * context passed to the module's OnLoad is a real guest struct. Every other
 * context the guest sees is a host handle. */
static int guestGetApi(const char *name, void *out);
static int errnoFromCode(int code);
static struct {
    void *getapi;
    h32 handle;
} load_ctx = {(void *)guestGetApi, 0};

static inline h32 H(const void *ctx) {
    if (ctx == (const void *)&load_ctx) return load_ctx.handle;
    return (h32)(uintptr_t)ctx;
}

/* ------------------------------------------------------------------------- */
/* Memory                                                                    */
/* ------------------------------------------------------------------------- */

static void oom(void) {
    host_assert_fail("guest out of memory", __FILE__, __LINE__);
    abort();
}

static void *gAlloc(size_t n) {
    void *p = malloc(n);
    if (!p && n) oom();
    return p;
}
static void *gCalloc(size_t n, size_t sz) {
    void *p = calloc(n, sz);
    if (!p && n && sz) oom();
    return p;
}
static void *gRealloc(void *p, size_t n) {
    void *r = realloc(p, n);
    if (!r && n) oom();
    return r;
}
static void gFree(void *p) {
    free(p);
}
static char *gStrdup(const char *s) {
    char *r = strdup(s);
    if (!r) oom();
    return r;
}
static size_t gMallocSize(void *p) {
    return malloc_usable_size(p);
}
static void gAssert(const char *estr, const char *file, int line) {
    host_assert_fail(estr, file, line);
}

/* ------------------------------------------------------------------------- */
/* Strings (guest-only)                                                      */
/* ------------------------------------------------------------------------- */

struct ValkeyModuleString {
    char *ptr;
    uint32_t len;
    uint32_t cap;
    uint32_t flags;
};
_Static_assert(sizeof(struct ValkeyModuleString) == sizeof(vkwString), "string layout");

/* A string whose bytes follow the struct in the same allocation. */
static ValkeyModuleString *strAlloc(size_t len) {
    ValkeyModuleString *s = gAlloc(sizeof(*s) + len + 1);
    s->ptr = (char *)(s + 1);
    s->ptr[len] = '\0';
    s->len = len;
    s->cap = len;
    s->flags = VKW_STR_INLINE;
    return s;
}

static ValkeyModuleString *strNew(const char *p, size_t len) {
    ValkeyModuleString *s = strAlloc(len);
    if (len) memcpy(s->ptr, p, len);
    return s;
}

static ValkeyModuleString *gCreateString(ValkeyModuleCtx *ctx, const char *p, size_t len) {
    (void)ctx;
    return strNew(p, len);
}

static ValkeyModuleString *strVPrintf(const char *fmt, va_list ap) {
    va_list cp;
    va_copy(cp, ap);
    char buf[256];
    int n = vsnprintf(buf, sizeof(buf), fmt, cp);
    va_end(cp);
    if (n < 0) n = 0;
    if ((size_t)n < sizeof(buf)) return strNew(buf, n);
    ValkeyModuleString *s = strAlloc(n);
    vsnprintf(s->ptr, n + 1, fmt, ap);
    return s;
}

static ValkeyModuleString *gCreateStringPrintf(ValkeyModuleCtx *ctx, const char *fmt, ...) {
    (void)ctx;
    va_list ap;
    va_start(ap, fmt);
    ValkeyModuleString *s = strVPrintf(fmt, ap);
    va_end(ap);
    return s;
}

static void gFreeString(ValkeyModuleCtx *ctx, ValkeyModuleString *s) {
    (void)ctx;
    if (!s || (s->flags & VKW_STR_BORROWED)) return;
    if (!(s->flags & VKW_STR_INLINE)) free(s->ptr);
    free(s);
}

static const char *gStringPtrLen(const ValkeyModuleString *s, size_t *len) {
    if (len) *len = s->len;
    return s->ptr;
}

static int gStringAppendBuffer(ValkeyModuleCtx *ctx, ValkeyModuleString *s, const char *buf, size_t len) {
    (void)ctx;
    if (s->flags & VKW_STR_BORROWED) return VALKEYMODULE_ERR;
    if (s->len + len > s->cap) {
        size_t ncap = (s->len + len) * 2;
        if (s->flags & VKW_STR_INLINE) {
            char *p = gAlloc(ncap + 1);
            memcpy(p, s->ptr, s->len);
            s->ptr = p;
            s->flags &= ~VKW_STR_INLINE;
        } else {
            s->ptr = gRealloc(s->ptr, ncap + 1);
        }
        s->cap = ncap;
    }
    memcpy(s->ptr + s->len, buf, len);
    s->len += len;
    s->ptr[s->len] = '\0';
    return VALKEYMODULE_OK;
}

static int gStringToLongLong(const ValkeyModuleString *s, long long *ll) {
    const char *p = s->ptr;
    if (s->len == 0 || s->len > 20) return VALKEYMODULE_ERR;
    if (p[0] == ' ' || p[0] == '+' || (p[0] == '0' && s->len > 1)) return VALKEYMODULE_ERR;
    char *end;
    errno = 0;
    long long v = strtoll(p, &end, 10);
    if (errno || end != p + s->len) return VALKEYMODULE_ERR;
    *ll = v;
    return VALKEYMODULE_OK;
}

/* ------------------------------------------------------------------------- */
/* Logging                                                                   */
/* ------------------------------------------------------------------------- */

static void gLog(ValkeyModuleCtx *ctx, const char *level, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    ValkeyModuleString *s = strVPrintf(fmt, ap);
    va_end(ap);
    host_log(H(ctx), level, s->ptr, s->len);
    gFreeString(NULL, s);
}

/* ------------------------------------------------------------------------- */
/* Module registration                                                       */
/* ------------------------------------------------------------------------- */

static void gSetModuleAttribs(ValkeyModuleCtx *ctx, const char *name, int ver, int apiver) {
    (void)ctx, (void)name, (void)ver, (void)apiver; /* The host module owns the module identity. */
}
static void gSetModuleOptions(ValkeyModuleCtx *ctx, int options) {
    host_set_module_options(H(ctx), options);
}
static int gLoadConfigs(ValkeyModuleCtx *ctx) {
    (void)ctx;
    return VALKEYMODULE_OK;
}

static ValkeyModuleScriptingEngineCtx *engine_ctx = NULL;
static ValkeyModuleScriptingEngineMethods engine_methods;

static int gRegisterScriptingEngine(ValkeyModuleCtx *ctx,
                                    const char *name,
                                    ValkeyModuleScriptingEngineCtx *ectx,
                                    ValkeyModuleScriptingEngineMethods *methods) {
    engine_ctx = ectx;
    engine_methods = *methods;
    return host_register_engine(H(ctx), name);
}

static int gUnregisterScriptingEngine(ValkeyModuleCtx *ctx, const char *name) {
    return host_unregister_engine(H(ctx), name);
}

/* ------------------------------------------------------------------------- */
/* ValkeyModule_Call and call replies                                        */
/* ------------------------------------------------------------------------- */

/* Guest wrapper around a host call reply. String contents are copied into
 * the guest on first access and live until the root reply is freed. */
struct ValkeyModuleCallReply {
    h32 h;
    char *str;
    size_t str_len;
    struct ValkeyModuleCallReply *root;
    struct ValkeyModuleCallReply *next; /* chain of every wrapper owned by root */
};

static ValkeyModuleCallReply *replyWrap(h32 h, ValkeyModuleCallReply *root) {
    if (!h) return NULL;
    ValkeyModuleCallReply *r = gCalloc(1, sizeof(*r));
    r->h = h;
    r->root = root ? root : r;
    if (root) {
        r->next = root->next;
        root->next = r;
    }
    return r;
}

static ValkeyModuleCallReply *gCall(ValkeyModuleCtx *ctx, const char *cmd, const char *fmt, ...) {
    ValkeyModuleString *argv[64];
    int argc = 0;
    char flags[32];
    int nflags = 0;
    va_list ap;
    va_start(ap, fmt);
    for (const char *p = fmt; *p; p++) {
        if (argc == 64) break;
        if (*p == 'c') {
            const char *s = va_arg(ap, const char *);
            argv[argc++] = strNew(s, strlen(s));
        } else if (*p == 'b') {
            const char *s = va_arg(ap, const char *);
            size_t l = va_arg(ap, size_t);
            argv[argc++] = strNew(s, l);
        } else if (*p == 's') {
            ValkeyModuleString *s = va_arg(ap, ValkeyModuleString *);
            argv[argc++] = strNew(s->ptr, s->len);
        } else if (*p == 'l') {
            long long v = va_arg(ap, long long);
            char buf[32];
            int n = snprintf(buf, sizeof(buf), "%lld", v);
            argv[argc++] = strNew(buf, n);
        } else if (*p == 'v') {
            ValkeyModuleString **v = va_arg(ap, ValkeyModuleString **);
            size_t vn = va_arg(ap, size_t);
            for (size_t i = 0; i < vn && argc < 64; i++) argv[argc++] = strNew(v[i]->ptr, v[i]->len);
        } else if (nflags < (int)sizeof(flags) - 1) {
            flags[nflags++] = *p;
        }
    }
    va_end(ap);
    flags[nflags] = '\0';
    replyFlush();
    h32 h = host_call(H(ctx), cmd, flags, argv, argc);
    for (int i = 0; i < argc; i++) gFreeString(NULL, argv[i]);
    return replyWrap(h, NULL);
}

static int gCallReplyType(ValkeyModuleCallReply *r) {
    if (!r) return VALKEYMODULE_REPLY_UNKNOWN;
    return host_reply_type(r->h);
}
static size_t gCallReplyLength(ValkeyModuleCallReply *r) {
    return host_reply_length(r->h);
}
static ValkeyModuleCallReply *gCallReplyArrayElement(ValkeyModuleCallReply *r, size_t idx) {
    return replyWrap(host_reply_element(r->h, idx), r->root);
}
static const char *gCallReplyStringPtr(ValkeyModuleCallReply *r, size_t *len) {
    if (!r->str) {
        char small[128];
        size_t n = host_reply_string(r->h, small, sizeof(small));
        r->str = gAlloc(n + 1);
        if (n < sizeof(small)) {
            memcpy(r->str, small, n);
        } else {
            host_reply_string(r->h, r->str, n + 1);
        }
        r->str[n] = '\0';
        r->str_len = n;
    }
    if (len) *len = r->str_len;
    return r->str;
}
static void gFreeCallReply(ValkeyModuleCallReply *r) {
    if (!r || r->root != r) return; /* Elements are freed with their root. */
    host_reply_free(r->h);
    while (r) {
        ValkeyModuleCallReply *next = r->next;
        free(r->str);
        free(r);
        r = next;
    }
}

/* ------------------------------------------------------------------------- */
/* ValkeyModule_CallArgv: the server.call() path                             */
/* ------------------------------------------------------------------------- */

static int errnoFromCode(int code) {
    switch (code) {
    case VKW_ERRNO_NONE: return 0;
    case VKW_ERRNO_EAGAIN: return EAGAIN;
    case VKW_ERRNO_EBADF: return EBADF;
    case VKW_ERRNO_EINVAL: return EINVAL;
    case VKW_ERRNO_ENOENT: return ENOENT;
    case VKW_ERRNO_EPERM: return EPERM;
    case VKW_ERRNO_EROFS: return EROFS;
    case VKW_ERRNO_ENETDOWN: return ENETDOWN;
    case VKW_ERRNO_ENOTSUP: return ENOTSUP;
    case VKW_ERRNO_EACCES: return EACCES;
    case VKW_ERRNO_ENOSPC: return ENOSPC;
    case VKW_ERRNO_ESPIPE: return ESPIPE;
    default: return EIO;
    }
}

void vkwDispatchReply(const char *buf, const ValkeyModuleReplyHandlers *handlers, void *reply_ctx);

/* The host runs the command and copies the raw RESP reply into guest memory
 * in one crossing. The guest then walks it with the server's own RESP parser
 * (resp_parser.c, see guest_resp.c) and invokes the Lua module's reply
 * handlers locally, so no per-element boundary crossings happen. */
#define CALL_SCRATCH_SIZE (16 * 1024)
static char call_scratch[CALL_SCRATCH_SIZE];

static int gCallArgv(ValkeyModuleCtx *ctx,
                     ValkeyModuleString **argv,
                     int argc,
                     int flags,
                     const ValkeyModuleReplyHandlers *handlers,
                     void *reply_ctx) {
    vkwCallResult res = {.buf = (uint32_t)(uintptr_t)call_scratch, .cap = CALL_SCRATCH_SIZE};
    replyFlush();
    host_call_argv(H(ctx), argv, argc, flags, &res);
    if (handlers && res.len) {
        char *buf = (char *)(uintptr_t)res.buf;
        int cont = 1;
        errno = errnoFromCode(res.dispatch_errno);
        if (handlers->onRespAvailable) cont = handlers->onRespAvailable(reply_ctx, ctx, buf, res.len);
        if (cont) vkwDispatchReply(buf, handlers, reply_ctx);
    }
    if (res.allocated) free((void *)(uintptr_t)res.buf);
    errno = errnoFromCode(res.final_errno);
    return res.ret;
}

/* ------------------------------------------------------------------------- */
/* Server info, users, ACL, execution state                                  */
/* ------------------------------------------------------------------------- */

struct ValkeyModuleServerInfoData {
    h32 h;
    char **fields;
    int nfields;
};

static ValkeyModuleServerInfoData *gGetServerInfo(ValkeyModuleCtx *ctx, const char *section) {
    h32 h = host_server_info(H(ctx), section);
    if (!h) return NULL;
    ValkeyModuleServerInfoData *d = gCalloc(1, sizeof(*d));
    d->h = h;
    return d;
}

static const char *gServerInfoGetFieldC(ValkeyModuleServerInfoData *d, const char *field) {
    char small[256];
    int n = host_server_info_field(d->h, field, small, sizeof(small));
    if (n < 0) return NULL;
    char *v = gAlloc(n + 1);
    if ((size_t)n < sizeof(small)) {
        memcpy(v, small, n);
    } else {
        host_server_info_field(d->h, field, v, n + 1);
    }
    v[n] = '\0';
    d->fields = gRealloc(d->fields, sizeof(char *) * (d->nfields + 1));
    d->fields[d->nfields++] = v;
    return v;
}

static void gFreeServerInfo(ValkeyModuleCtx *ctx, ValkeyModuleServerInfoData *d) {
    host_server_info_free(H(ctx), d->h);
    for (int i = 0; i < d->nfields; i++) free(d->fields[i]);
    free(d->fields);
    free(d);
}

static int gGetSelectedDb(ValkeyModuleCtx *ctx) {
    return host_selected_db(H(ctx));
}

static ValkeyModuleString *gGetCurrentUserName(ValkeyModuleCtx *ctx) {
    char buf[512];
    size_t n = host_current_user_name(H(ctx), buf, sizeof(buf));
    if (n < sizeof(buf)) return strNew(buf, n);
    ValkeyModuleString *s = strAlloc(n);
    host_current_user_name(H(ctx), s->ptr, n + 1);
    s->ptr[n] = '\0';
    return s;
}

static ValkeyModuleUser *gGetModuleUserFromUserName(ValkeyModuleString *name) {
    return (ValkeyModuleUser *)(uintptr_t)host_user_from_name(name->ptr, name->len);
}
static int gFreeModuleUser(ValkeyModuleUser *u) {
    return host_free_user(H(u));
}
static int gACLCheckPermissions(ValkeyModuleUser *u,
                                ValkeyModuleString **argv,
                                int argc,
                                int dbid,
                                ValkeyModuleACLLogEntryReason *denial_reason) {
    (void)denial_reason; /* The Lua module always passes NULL. */
    int r = host_acl_check(H(u), argv, argc, dbid);
    if (r == 0) return VALKEYMODULE_OK;
    errno = errnoFromCode(r - 1);
    return VALKEYMODULE_ERR;
}

static ValkeyModuleScriptingEngineExecutionState gGetFunctionExecutionState(ValkeyModuleScriptingEngineServerRuntimeCtx *run) {
    replyFlush();
    return host_exec_state(H(run));
}

/* ------------------------------------------------------------------------- */
/* Replies to the calling client                                             */
/* ------------------------------------------------------------------------- */

enum {
    AGG_ARRAY = 0,
    AGG_MAP = 1,
    AGG_SET = 2
};

/* Replies are encoded into a buffer and handed to the host in one crossing
 * (host_reply_batch). The buffer is flushed when it fills, when the context
 * changes, before any import that runs server code and before the exports
 * that can reply return to the host. Records are vkwReplyOp plus, for
 * strings, len bytes and a NUL. Larger strings go straight to their own
 * import after a flush. */
#define REPLY_BUF_SIZE (64 * 1024)
static _Alignas(8) unsigned char reply_buf[REPLY_BUF_SIZE];
static size_t reply_len = 0;
static h32 reply_ctx = 0;

static void replyFlush(void) {
    if (!reply_len) return;
    host_reply_batch(reply_ctx, reply_buf, reply_len);
    reply_len = 0;
}

/* Room for one record with extra string bytes, or NULL if it never fits. */
static vkwReplyOp *replyAdd(ValkeyModuleCtx *ctx, int op, size_t extra, int is_str) {
    size_t need = is_str ? VKW_REPLY_OP_SIZE(extra) : sizeof(vkwReplyOp);
    if (need > REPLY_BUF_SIZE) {
        replyFlush();
        return NULL;
    }
    h32 h = H(ctx);
    if (h != reply_ctx || reply_len + need > REPLY_BUF_SIZE) {
        replyFlush();
        reply_ctx = h;
    }
    vkwReplyOp *r = (vkwReplyOp *)(reply_buf + reply_len);
    reply_len += need;
    r->op = op;
    r->len = extra;
    return r;
}

static int replyStr(ValkeyModuleCtx *ctx, int op, int32_t arg, const char *buf, size_t len) {
    vkwReplyOp *r = replyAdd(ctx, op, len, 1);
    if (!r) return -1;
    r->arg = arg;
    if (len) memcpy(r + 1, buf, len);
    ((char *)(r + 1))[len] = '\0';
    return VALKEYMODULE_OK;
}

static int replyError(ValkeyModuleCtx *ctx, int update_stats, const char *msg, size_t len) {
    if (replyStr(ctx, VKW_REPLY_ERROR, update_stats, msg, len) == VALKEYMODULE_OK) return VALKEYMODULE_OK;
    return host_reply_error(H(ctx), update_stats, msg, len);
}
static int gReplyWithError(ValkeyModuleCtx *ctx, const char *err) {
    return replyError(ctx, -1, err, strlen(err));
}
static int replyErrorV(ValkeyModuleCtx *ctx, int update_stats, const char *fmt, va_list ap) {
    ValkeyModuleString *s = strVPrintf(fmt, ap);
    int r = replyError(ctx, update_stats, s->ptr, s->len);
    gFreeString(NULL, s);
    return r;
}
static int gReplyWithErrorFormat(ValkeyModuleCtx *ctx, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = replyErrorV(ctx, -2, fmt, ap);
    va_end(ap);
    return r;
}
static int gReplyWithCustomErrorFormat(ValkeyModuleCtx *ctx, int update_error_stats, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = replyErrorV(ctx, update_error_stats ? 1 : 0, fmt, ap);
    va_end(ap);
    return r;
}
static int gReplyWithSimpleString(ValkeyModuleCtx *ctx, const char *msg) {
    size_t len = strlen(msg);
    if (replyStr(ctx, VKW_REPLY_SIMPLE_STRING, 0, msg, len) == VALKEYMODULE_OK) return VALKEYMODULE_OK;
    return host_reply_simple_string(H(ctx), msg, len);
}
static int gReplyWithStringBuffer(ValkeyModuleCtx *ctx, const char *buf, size_t len) {
    if (replyStr(ctx, VKW_REPLY_STRING, 0, buf, len) == VALKEYMODULE_OK) return VALKEYMODULE_OK;
    return host_reply_string_buffer(H(ctx), buf, len);
}
static int gReplyWithBigNumber(ValkeyModuleCtx *ctx, const char *b, size_t len) {
    if (replyStr(ctx, VKW_REPLY_BIGNUMBER, 0, b, len) == VALKEYMODULE_OK) return VALKEYMODULE_OK;
    return host_reply_bignumber(H(ctx), b, len);
}
static int gReplyWithVerbatimStringType(ValkeyModuleCtx *ctx, const char *b, size_t len, const char *ext) {
    int32_t e;
    memcpy(&e, ext, 3);
    ((char *)&e)[3] = '\0';
    if (replyStr(ctx, VKW_REPLY_VERBATIM, e, b, len) == VALKEYMODULE_OK) return VALKEYMODULE_OK;
    return host_reply_verbatim(H(ctx), b, len, ext);
}
static int replyNum(ValkeyModuleCtx *ctx, int op, int32_t arg, int64_t num) {
    vkwReplyOp *r = replyAdd(ctx, op, 0, 0);
    r->arg = arg;
    r->num = num;
    return VALKEYMODULE_OK;
}
static int gReplyWithLongLong(ValkeyModuleCtx *ctx, long long ll) {
    return replyNum(ctx, VKW_REPLY_LONGLONG, 0, ll);
}
static int gReplyWithNull(ValkeyModuleCtx *ctx) {
    return replyNum(ctx, VKW_REPLY_NULL, 0, 0);
}
static int gReplyWithBool(ValkeyModuleCtx *ctx, int b) {
    return replyNum(ctx, VKW_REPLY_BOOL, b, 0);
}
static int gReplyWithDouble(ValkeyModuleCtx *ctx, double d) {
    int64_t bits;
    memcpy(&bits, &d, sizeof(bits));
    return replyNum(ctx, VKW_REPLY_DOUBLE, 0, bits);
}
static int gReplyWithArray(ValkeyModuleCtx *ctx, long len) {
    return replyNum(ctx, VKW_REPLY_AGGREGATE, AGG_ARRAY, len);
}
static int gReplyWithMap(ValkeyModuleCtx *ctx, long len) {
    return replyNum(ctx, VKW_REPLY_AGGREGATE, AGG_MAP, len);
}
static int gReplyWithSet(ValkeyModuleCtx *ctx, long len) {
    return replyNum(ctx, VKW_REPLY_AGGREGATE, AGG_SET, len);
}
static void gReplySetArrayLength(ValkeyModuleCtx *ctx, long len) {
    replyNum(ctx, VKW_REPLY_SET_LENGTH, AGG_ARRAY, len);
}
static void gReplySetMapLength(ValkeyModuleCtx *ctx, long len) {
    replyNum(ctx, VKW_REPLY_SET_LENGTH, AGG_MAP, len);
}
static void gReplySetSetLength(ValkeyModuleCtx *ctx, long len) {
    replyNum(ctx, VKW_REPLY_SET_LENGTH, AGG_SET, len);
}

/* ------------------------------------------------------------------------- */
/* Debugger                                                                  */
/* ------------------------------------------------------------------------- */

static void gDebuggerLog(ValkeyModuleString *msg, int truncate) {
    /* Native semantics: ownership of msg moves to the debugger log. */
    replyFlush();
    host_dbg_log(msg->ptr, msg->len, truncate);
    gFreeString(NULL, msg);
}
static void gDebuggerFlushLogs(void) {
    replyFlush();
    host_dbg_flush();
}
static void gDebuggerLogRespReplyStr(const char *reply) {
    replyFlush();
    host_dbg_log_resp(reply);
}
static void gDebuggerProcessCommands(int *client_disconnected, ValkeyModuleString **err) {
    char buf[1024];
    replyFlush();
    int n = host_dbg_process(client_disconnected, buf, sizeof(buf));
    if (n < 0) {
        *err = NULL;
        return;
    }
    if ((size_t)n >= sizeof(buf)) n = sizeof(buf) - 1;
    /* debug_lua.c releases this with ValkeyModule_Free(), so allocate the
     * struct and its buffer as one block. */
    ValkeyModuleString *s = gAlloc(sizeof(*s) + n + 1);
    s->ptr = (char *)(s + 1);
    memcpy(s->ptr, buf, n);
    s->ptr[n] = '\0';
    s->len = s->cap = n;
    s->flags = VKW_STR_BORROWED;
    *err = s;
}

/* ------------------------------------------------------------------------- */
/* API binding                                                               */
/* ------------------------------------------------------------------------- */

static const struct {
    const char *name;
    void *fn;
} api_table[] = {
#define API(n, f) {"ValkeyModule_" #n, (void *)f}
    API(Alloc, gAlloc),
    API(TryAlloc, malloc),
    API(Calloc, gCalloc),
    API(TryCalloc, calloc),
    API(Realloc, gRealloc),
    API(TryRealloc, realloc),
    API(Free, gFree),
    API(Strdup, gStrdup),
    API(MallocSize, gMallocSize),
    API(_Assert, gAssert),
    API(Log, gLog),
    API(CreateString, gCreateString),
    API(CreateStringPrintf, gCreateStringPrintf),
    API(FreeString, gFreeString),
    API(StringPtrLen, gStringPtrLen),
    API(StringAppendBuffer, gStringAppendBuffer),
    API(StringToLongLong, gStringToLongLong),
    API(Call, gCall),
    API(CallArgv, gCallArgv),
    API(CallReplyType, gCallReplyType),
    API(CallReplyLength, gCallReplyLength),
    API(CallReplyArrayElement, gCallReplyArrayElement),
    API(CallReplyStringPtr, gCallReplyStringPtr),
    API(FreeCallReply, gFreeCallReply),
    API(ReplyWithError, gReplyWithError),
    API(ReplyWithErrorFormat, gReplyWithErrorFormat),
    API(ReplyWithCustomErrorFormat, gReplyWithCustomErrorFormat),
    API(ReplyWithSimpleString, gReplyWithSimpleString),
    API(ReplyWithStringBuffer, gReplyWithStringBuffer),
    API(ReplyWithLongLong, gReplyWithLongLong),
    API(ReplyWithNull, gReplyWithNull),
    API(ReplyWithBool, gReplyWithBool),
    API(ReplyWithDouble, gReplyWithDouble),
    API(ReplyWithBigNumber, gReplyWithBigNumber),
    API(ReplyWithVerbatimStringType, gReplyWithVerbatimStringType),
    API(ReplyWithArray, gReplyWithArray),
    API(ReplyWithMap, gReplyWithMap),
    API(ReplyWithSet, gReplyWithSet),
    API(ReplySetArrayLength, gReplySetArrayLength),
    API(ReplySetMapLength, gReplySetMapLength),
    API(ReplySetSetLength, gReplySetSetLength),
    API(GetServerInfo, gGetServerInfo),
    API(ServerInfoGetFieldC, gServerInfoGetFieldC),
    API(FreeServerInfo, gFreeServerInfo),
    API(GetSelectedDb, gGetSelectedDb),
    API(GetCurrentUserName, gGetCurrentUserName),
    API(GetModuleUserFromUserName, gGetModuleUserFromUserName),
    API(FreeModuleUser, gFreeModuleUser),
    API(ACLCheckPermissions, gACLCheckPermissions),
    API(GetFunctionExecutionState, gGetFunctionExecutionState),
    API(SetModuleAttribs, gSetModuleAttribs),
    API(SetModuleOptions, gSetModuleOptions),
    API(LoadConfigs, gLoadConfigs),
    API(RegisterScriptingEngine, gRegisterScriptingEngine),
    API(UnregisterScriptingEngine, gUnregisterScriptingEngine),
    API(ScriptingEngineDebuggerLog, gDebuggerLog),
    API(ScriptingEngineDebuggerFlushLogs, gDebuggerFlushLogs),
    API(ScriptingEngineDebuggerLogRespReplyStr, gDebuggerLogRespReplyStr),
    API(ScriptingEngineDebuggerProcessCommands, gDebuggerProcessCommands),
#undef API
};

static int guestGetApi(const char *name, void *out) {
    for (size_t i = 0; i < sizeof(api_table) / sizeof(api_table[0]); i++) {
        if (!strcmp(api_table[i].name, name)) {
            *(void **)out = api_table[i].fn;
            return VALKEYMODULE_OK;
        }
    }
    /* Unimplemented APIs stay NULL; the Lua module does not use them. */
    *(void **)out = NULL;
    return VALKEYMODULE_ERR;
}

/* ------------------------------------------------------------------------- */
/* Exports called by the host                                                */
/* ------------------------------------------------------------------------- */

int ValkeyModule_OnLoad(ValkeyModuleCtx *ctx, ValkeyModuleString **argv, int argc);
int ValkeyModule_OnUnload(ValkeyModuleCtx *ctx);

EXPORT(vkw_malloc)
void *vkwMalloc(size_t n) {
    return malloc(n);
}
EXPORT(vkw_free)
void vkwFree(void *p) {
    free(p);
}

/* A buffer the host writes call arguments and source code into. Calls into
 * the engine do not nest (a script cannot run EVAL or FUNCTION LOAD), but the
 * debugger runs commands while a script is suspended, so it has its own. */
static void *scratch[2];
static size_t scratch_cap[2];
EXPORT(vkw_scratch)
void *vkwScratch(int which, size_t n) {
    if (n > scratch_cap[which]) {
        free(scratch[which]);
        scratch[which] = malloc(n);
        scratch_cap[which] = scratch[which] ? n : 0;
    }
    return scratch[which];
}

EXPORT(vkw_onload)
int vkwOnLoad(h32 ctx) {
    load_ctx.handle = ctx;
    int r = ValkeyModule_OnLoad((ValkeyModuleCtx *)&load_ctx, NULL, 0);
    load_ctx.handle = 0;
    return r;
}

EXPORT(vkw_onunload)
int vkwOnUnload(h32 ctx) {
    return ValkeyModule_OnUnload((ValkeyModuleCtx *)(uintptr_t)ctx);
}

#define CTX(h) ((ValkeyModuleCtx *)(uintptr_t)(h))

EXPORT(vkw_compile)
ValkeyModuleScriptingEngineCompiledFunction **vkwCompile(h32 ctx,
                                                         int type,
                                                         const char *code,
                                                         size_t code_len,
                                                         size_t timeout,
                                                         size_t *out_n,
                                                         ValkeyModuleString **err) {
    *out_n = 0;
    *err = NULL;
    return engine_methods.compile_code(CTX(ctx), engine_ctx, type, code, code_len, timeout, out_n, err);
}

EXPORT(vkw_free_string)
void vkwFreeString(ValkeyModuleString *s) {
    gFreeString(NULL, s);
}

/* argv points to an array of nkeys + nargs borrowed strings written by the host. */
EXPORT(vkw_call)
void vkwCall(h32 ctx,
             h32 run_ctx,
             ValkeyModuleScriptingEngineCompiledFunction *cf,
             int type,
             ValkeyModuleString **argv,
             size_t nkeys,
             size_t nargs) {
    engine_methods.call_function(CTX(ctx), engine_ctx, (void *)(uintptr_t)run_ctx, cf, type, argv, nkeys,
                                 argv + nkeys, nargs);
    replyFlush();
}

EXPORT(vkw_free_function)
void vkwFreeFunction(h32 ctx, int type, ValkeyModuleScriptingEngineCompiledFunction *cf) {
    engine_methods.free_function(CTX(ctx), engine_ctx, type, cf);
}

EXPORT(vkw_function_overhead)
size_t vkwFunctionOverhead(h32 ctx, ValkeyModuleScriptingEngineCompiledFunction *cf) {
    return engine_methods.get_function_memory_overhead(CTX(ctx), cf);
}

/* Returns the lazy reset callback for an async reset. The host runs it on
 * the main thread later (the store is single threaded), after the core has
 * released the old functions. */
EXPORT(vkw_reset_env)
void *vkwResetEnv(h32 ctx, int type, int async) {
    if (async) {
        /* The old state stays alive next to the new one until the callback
         * runs, inside the same capped linear memory. Drop its garbage first:
         * Lua 5.1 loops forever if allocation fails while creating a state. */
        luaEngineCtx *e = engine_ctx;
        lua_gc(type == VMSE_EVAL ? e->eval_lua : e->function_lua, LUA_GCCOLLECT, 0);
    }
    return engine_methods.reset_env(CTX(ctx), engine_ctx, type, async);
}

EXPORT(vkw_run_lazy_reset)
void vkwRunLazyReset(ValkeyModuleScriptingEngineCallableLazyEnvReset *cb) {
    cb->engineLazyEnvResetCallback(cb->context);
    free(cb);
}

EXPORT(vkw_memory_info)
void vkwGetMemoryInfo(h32 ctx, int type, vkwMemoryInfo *out) {
    ValkeyModuleScriptingEngineMemoryInfo mi = engine_methods.get_memory_info(CTX(ctx), engine_ctx, type);
    out->used_memory = mi.used_memory;
    out->engine_memory_overhead = mi.engine_memory_overhead;
}

EXPORT(vkw_debugger_enable)
int vkwDebuggerEnable(h32 ctx, int type, const ValkeyModuleScriptingEngineDebuggerCommand **cmds, size_t *len) {
    if (!engine_methods.debugger_enable) return VMSE_DEBUG_NOT_SUPPORTED;
    return engine_methods.debugger_enable(CTX(ctx), engine_ctx, type, cmds, len);
}
EXPORT(vkw_debugger_disable)
void vkwDebuggerDisable(h32 ctx, int type) {
    engine_methods.debugger_disable(CTX(ctx), engine_ctx, type);
    replyFlush();
}
EXPORT(vkw_debugger_start)
void vkwDebuggerStart(h32 ctx, int type, ValkeyModuleString *source) {
    engine_methods.debugger_start(CTX(ctx), engine_ctx, type, source);
    replyFlush();
}
EXPORT(vkw_debugger_end)
void vkwDebuggerEnd(h32 ctx, int type) {
    engine_methods.debugger_end(CTX(ctx), engine_ctx, type);
    replyFlush();
}
EXPORT(vkw_debugger_cmd)
int vkwDebuggerCmd(ValkeyModuleScriptingEngineDebuggerCommandHandlerFunc handler,
                   ValkeyModuleString **argv,
                   size_t argc,
                   void *context) {
    int r = handler(argv, argc, context ? context : engine_ctx);
    replyFlush();
    return r;
}

_Static_assert(sizeof(ValkeyModuleScriptingEngineCompiledFunction) == sizeof(vkwCompiledFunction), "cf layout");
_Static_assert(__builtin_offsetof(ValkeyModuleScriptingEngineCompiledFunction, f_flags) ==
                   __builtin_offsetof(vkwCompiledFunction, f_flags),
               "cf layout");
_Static_assert(sizeof(ValkeyModuleScriptingEngineDebuggerCommand) == sizeof(vkwDebuggerCommand), "dbg layout");
_Static_assert(sizeof(ValkeyModuleScriptingEngineDebuggerCommandParam) == sizeof(vkwDebuggerParam), "dbg layout");
