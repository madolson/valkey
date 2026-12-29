/*
 * Copyright (c) Valkey Contributors
 * All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * RESP reply walking inside the guest. Reuses the server's resp_parser.c
 * unchanged; server.h and valkey_strtod.h are suppressed through their
 * include guards and the two helpers it needs are provided here.
 */

#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>

#define VALKEY_H
#define VALKEY_STRTOD_H
#define C_OK 0
#define C_ERR -1
#define MAX_LONG_DOUBLE_CHARS 5 * 1024

/* Strict string to long long, same contract as util.c string2ll(). */
static int string2ll(const char *s, size_t slen, long long *value) {
    const char *p = s;
    size_t plen = 0;
    int negative = 0;
    unsigned long long v;

    if (plen == slen || slen >= 21) return 0;
    if (slen == 1 && p[0] == '0') {
        if (value != NULL) *value = 0;
        return 1;
    }
    if (p[0] == '-') {
        negative = 1;
        p++;
        plen++;
        if (plen == slen) return 0;
    }
    if (p[0] >= '1' && p[0] <= '9') {
        v = p[0] - '0';
        p++;
        plen++;
    } else {
        return 0;
    }
    while (plen < slen && p[0] >= '0' && p[0] <= '9') {
        if (v > (ULLONG_MAX / 10)) return 0;
        v *= 10;
        if (v > (ULLONG_MAX - (p[0] - '0'))) return 0;
        v += p[0] - '0';
        p++;
        plen++;
    }
    if (plen < slen) return 0;
    if (negative) {
        if (v > ((unsigned long long)(-(LLONG_MIN + 1)) + 1)) return 0;
        if (value != NULL) *value = -v;
    } else {
        if (v > LLONG_MAX) return 0;
        if (value != NULL) *value = v;
    }
    return 1;
}

/* Replies come from the server and are '\r'-terminated, so strtod stops at
 * the right place without needing a copy. */
static double valkey_strtod_n(const char *str, size_t len, char **endptr) {
    (void)len;
    return strtod(str, endptr);
}

#include "../../../resp_parser.c"

#include "../../../valkeymodule.h"
#define UNUSED(x) (void)(x)

/* Copied from src/call_reply.c: dispatch of resp_parser callbacks to ValkeyModuleReplyHandlers. */

/* Internal pairing of a const callback table with its associated context.
 * Created on the stack by callers so the public ValkeyModuleReplyHandlers
 * struct remains immutable (no context field). The recursive-descent parser
 * receives a pointer to one of these as its opaque `ctx` argument. */
typedef struct {
    const ValkeyModuleReplyHandlers *handlers;
    void *context;
} RespHandlersCtx;

static void replyHandlersNull(void *ctx, const char *proto, size_t proto_len) {
    UNUSED(proto);
    UNUSED(proto_len);
    RespHandlersCtx *w = (RespHandlersCtx *)ctx;
    if (!w->handlers->null) return;
    w->handlers->null(w->context);
}

static void replyHandlersBulkString(void *ctx, const char *str, size_t len, const char *proto, size_t proto_len) {
    UNUSED(proto);
    UNUSED(proto_len);
    RespHandlersCtx *w = (RespHandlersCtx *)ctx;
    if (!w->handlers->bulkString) return;
    w->handlers->bulkString(w->context, str, len);
}

static void replyHandlersNullBulkString(void *ctx, const char *proto, size_t proto_len) {
    UNUSED(proto);
    UNUSED(proto_len);
    RespHandlersCtx *w = (RespHandlersCtx *)ctx;
    if (!w->handlers->nullBulkString) return;
    w->handlers->nullBulkString(w->context);
}

static void replyHandlersNullArray(void *ctx, const char *proto, size_t proto_len) {
    UNUSED(proto);
    UNUSED(proto_len);
    RespHandlersCtx *w = (RespHandlersCtx *)ctx;
    if (!w->handlers->nullArray) return;
    w->handlers->nullArray(w->context);
}

static void replyHandlersError(void *ctx, const char *str, size_t len, const char *proto, size_t proto_len) {
    UNUSED(proto);
    UNUSED(proto_len);
    RespHandlersCtx *w = (RespHandlersCtx *)ctx;
    if (!w->handlers->error) return;
    w->handlers->error(w->context, str, len);
}

static void replyHandlersSimpleStr(void *ctx, const char *str, size_t len, const char *proto, size_t proto_len) {
    UNUSED(proto);
    UNUSED(proto_len);
    RespHandlersCtx *w = (RespHandlersCtx *)ctx;
    if (!w->handlers->simpleString) return;
    w->handlers->simpleString(w->context, str, len);
}

static void replyHandlersLong(void *ctx, long long val, const char *proto, size_t proto_len) {
    UNUSED(proto);
    UNUSED(proto_len);
    RespHandlersCtx *w = (RespHandlersCtx *)ctx;
    if (!w->handlers->integer) return;
    w->handlers->integer(w->context, val);
}

static void replyHandlersArray(ReplyParser *parser, void *ctx, size_t len, const char *proto) {
    UNUSED(proto);
    RespHandlersCtx *w = (RespHandlersCtx *)ctx;
    if (w->handlers->arrayStart) w->handlers->arrayStart(w->context, len);
    /* Always consume all child elements to keep the parser in sync,
     * regardless of whether the start/end callbacks are set. */
    for (size_t i = 0; i < len; i++) {
        parseReply(parser, ctx);
    }
    if (w->handlers->arrayEnd) w->handlers->arrayEnd(w->context);
}

static void replyHandlersSet(ReplyParser *parser, void *ctx, size_t len, const char *proto) {
    UNUSED(proto);
    RespHandlersCtx *w = (RespHandlersCtx *)ctx;
    if (w->handlers->setStart) w->handlers->setStart(w->context, len);
    for (size_t i = 0; i < len; i++) {
        parseReply(parser, ctx);
    }
    if (w->handlers->setEnd) w->handlers->setEnd(w->context);
}

static void replyHandlersMap(ReplyParser *parser, void *ctx, size_t len, const char *proto) {
    UNUSED(proto);
    RespHandlersCtx *w = (RespHandlersCtx *)ctx;
    if (w->handlers->mapStart) w->handlers->mapStart(w->context, len);
    for (size_t i = 0; i < len; i++) {
        parseReply(parser, ctx);
        parseReply(parser, ctx);
    }
    if (w->handlers->mapEnd) w->handlers->mapEnd(w->context);
}

static void replyHandlersDouble(void *ctx, double val, const char *proto, size_t proto_len) {
    UNUSED(proto);
    UNUSED(proto_len);
    RespHandlersCtx *w = (RespHandlersCtx *)ctx;
    if (!w->handlers->doubleVal) return;
    w->handlers->doubleVal(w->context, val);
}

static void replyHandlersBool(void *ctx, int val, const char *proto, size_t proto_len) {
    UNUSED(proto);
    UNUSED(proto_len);
    RespHandlersCtx *w = (RespHandlersCtx *)ctx;
    if (!w->handlers->boolVal) return;
    w->handlers->boolVal(w->context, val);
}

static void replyHandlersBigNumber(void *ctx, const char *str, size_t len, const char *proto, size_t proto_len) {
    UNUSED(proto);
    UNUSED(proto_len);
    RespHandlersCtx *w = (RespHandlersCtx *)ctx;
    if (!w->handlers->bigNumber) return;
    w->handlers->bigNumber(w->context, str, len);
}

static void replyHandlersVerbatimString(void *ctx,
                                        const char *format,
                                        const char *str,
                                        size_t len,
                                        const char *proto,
                                        size_t proto_len) {
    UNUSED(proto);
    UNUSED(proto_len);
    RespHandlersCtx *w = (RespHandlersCtx *)ctx;
    if (!w->handlers->verbatimString) return;
    w->handlers->verbatimString(w->context, str, len, format);
}

static void replyHandlersAttribute(ReplyParser *parser, void *ctx, size_t len, const char *proto) {
    UNUSED(proto);
    RespHandlersCtx *w = (RespHandlersCtx *)ctx;
    if (w->handlers->attributeStart) w->handlers->attributeStart(w->context, len);
    for (size_t i = 0; i < len; i++) {
        parseReply(parser, ctx);
        parseReply(parser, ctx);
    }
    if (w->handlers->attributeEnd) w->handlers->attributeEnd(w->context);
    /* Always parse the element that follows the attribute section. */
    parseReply(parser, ctx);
}

static void replyHandlersParseError(void *ctx) {
    RespHandlersCtx *w = (RespHandlersCtx *)ctx;
    if (!w->handlers->replyParsingError) return;
    w->handlers->replyParsingError(w->context);
}

static const ReplyParserCallbacks ReplyHandlersParserCallbacks = {
    .null_callback = replyHandlersNull,
    .bulk_string_callback = replyHandlersBulkString,
    .null_bulk_string_callback = replyHandlersNullBulkString,
    .null_array_callback = replyHandlersNullArray,
    .error_callback = replyHandlersError,
    .simple_str_callback = replyHandlersSimpleStr,
    .long_callback = replyHandlersLong,
    .array_callback = replyHandlersArray,
    .set_callback = replyHandlersSet,
    .map_callback = replyHandlersMap,
    .double_callback = replyHandlersDouble,
    .bool_callback = replyHandlersBool,
    .big_number_callback = replyHandlersBigNumber,
    .verbatim_string_callback = replyHandlersVerbatimString,
    .attribute_callback = replyHandlersAttribute,
    .error = replyHandlersParseError,
};


void vkwDispatchReply(const char *buf, const ValkeyModuleReplyHandlers *handlers, void *reply_ctx) {
    RespHandlersCtx dispatch_ctx = {.handlers = handlers, .context = reply_ctx};
    ReplyParser parser = {.curr_location = buf, .callbacks = ReplyHandlersParserCallbacks};
    parseReply(&parser, &dispatch_ctx);
}
