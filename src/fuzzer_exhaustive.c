/*
 * Copyright (c) Valkey Contributors
 * All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 */

/* Exhaustive edge-case mode of the fuzzer (valkey-benchmark --fuzz-exhaustive).
 *
 * For every command in COMMAND DOCS this builds one valid baseline call, then changes one thing at
 * a time: the number of arguments, the value of one argument, the type and encoding of one key, one
 * optional token, and so on. Optional arguments are also given in pairs, and twice with different
 * values. Every variation runs in several contexts (RESP3, MULTI, a script, a restricted ACL user,
 * ...).
 *
 * A case is named <COMMAND>/<argument path>/<variant>@<context>, for example
 * "LPOP/count/llong-max@multi". The name depends only on the command docs, and each case creates
 * the keys it uses, so --fuzz-case <name> replays one case on its own. */
#include "fmacros.h"
#include <valkey/valkey.h>
#include "fuzzer_command_generator.h"
#include "cli_common.h"
#include "dict.h"
#include "sds.h"
#include "util.h"
#include "zmalloc.h"
#include <assert.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <poll.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

#define SLOW_CASE_MS 1000         /* A case that takes longer than this is reported. */
#define NO_REPLY_MS 5000          /* The server is alive but never completes the reply. */
#define SHORT_TTL_US 1100000      /* Longer than the shortest TTLs, which are one second. */
#define SERVER_TIMEOUT_SEC 60     /* The server is hung when it takes longer than this. */
#define BLOCKED_POLL_MS 50        /* How long to wait before checking if the client is blocked. */
#define MANY_ITEMS 1000           /* Number of items in the "many" variant of a multiple argument. */
#define BIG_STRING (1024 * 1024)  /* Size of the "1mb" string variant. */
#define REPLICA_ACK_MS 30000      /* Covers a replica that reconnects after CLIENT KILL. */
#define FAR_FUTURE_SEC 4102444800 /* 2100-01-01. A constant, so that every run sends the same commands. */

/* ---------------------------------------------------------------------------
 * Values
 * ------------------------------------------------------------------------- */

typedef struct {
    const char *name;
    const char *value;
    size_t len; /* 0 means strlen(value). */
} EdgeValue;

static const EdgeValue integerValues[] = {
    {"0", "0", 0},
    {"1", "1", 0},
    {"-1", "-1", 0},
    {"llong-max", "9223372036854775807", 0},
    {"llong-min", "-9223372036854775808", 0},
    {"llong-max+1", "9223372036854775808", 0},
    {"llong-min-1", "-9223372036854775809", 0},
    {"int-max+1", "2147483648", 0},
    {"empty", "", 0},
    {"abc", "abc", 0},
    {"1.5", "1.5", 0},
    {"leading-space", " 1", 0},
    {"plus-sign", "+1", 0},
    {"hex", "0x10", 0},
    {"exponent", "1e3", 0},
    {NULL, NULL, 0}};

static const EdgeValue doubleValues[] = {
    {"0", "0", 0},
    {"-0", "-0", 0},
    {"inf", "inf", 0},
    {"-inf", "-inf", 0},
    {"nan", "nan", 0},
    {"1e308", "1e308", 0},
    {"-1e308", "-1e308", 0},
    {"1e309", "1e309", 0},
    {"denormal", "4.9e-324", 0},
    {"empty", "", 0},
    {"abc", "abc", 0},
    {NULL, NULL, 0}};

static const EdgeValue unixTimeValues[] = {
    {"0", "0", 0},
    {"-1", "-1", 0},
    {"past", "1", 0},
    {"far-future", "253402300799000", 0}, /* The end of year 9999 in milliseconds. */
    {"llong-max", "9223372036854775807", 0},
    {NULL, NULL, 0}};

static const EdgeValue stringValues[] = {
    {"empty", "", 0},
    {"1-byte", "x", 0},
    {"nul-byte", "a\0b", 3},
    {"high-bit", "\xff\xfe\x80", 0},
    {"1mb", NULL, BIG_STRING},
    {NULL, NULL, 0}};

static const EdgeValue patternValues[] = {
    {"empty", "", 0},
    {"star", "*", 0},
    {"open-bracket", "[", 0},
    {"backslash", "\\", 0},
    {"open-range", "[a-", 0},
    {"100-stars", "****************************************************************************************************", 0},
    {NULL, NULL, 0}};

static const EdgeValue lexValues[] = {
    {"lex-inclusive", "[a", 0},
    {"lex-exclusive", "(a", 0},
    {"lex-empty-inclusive", "[", 0},
    {"lex-empty-exclusive", "(", 0},
    {"lex-min", "-", 0},
    {"lex-max", "+", 0},
    {NULL, NULL, 0}};

static const EdgeValue encodingValues[] = {
    {"i1", "i1", 0},
    {"i64", "i64", 0},
    {"i65", "i65", 0},
    {"u0", "u0", 0},
    {"u63", "u63", 0},
    {"u64", "u64", 0},
    {"i-1", "i-1", 0},
    {NULL, NULL, 0}};

/* Edge cases of arguments that have their own syntax. */
static const struct {
    const char *command;
    const char *arg;
    const EdgeValue *values;
} syntaxValues[] = {
    {"Z*LEX*", "min", lexValues},
    {"Z*LEX*", "max", lexValues},
    {"BITFIELD*", "encoding", encodingValues},
    {NULL, NULL, NULL}};

/* ---------------------------------------------------------------------------
 * Keys
 * ------------------------------------------------------------------------- */

/* The commands that create each kind of key. $K is the key, $L is a 100 byte string (longer than any
 * *-max-listpack-value) and $X is a 9000 byte string (longer than a quicklist node). */
typedef struct {
    const char *name;
    const char *setup[3];
} KeyFixture;

typedef enum {
    KEY_STRING = 0,
    KEY_LIST = 4,
    KEY_SET = 6,
    KEY_HASH = 9,
    KEY_ZSET = 12,
    KEY_GEO = 14,
    KEY_HLL = 15,
    KEY_STREAM = 17,
    KEY_PATH_HASH = 18,
    KEY_MISSING = 19,
    KEY_EMPTY_NAME,
    KEY_EXPIRED,
    KEY_KINDS
} KeyKind;

static const KeyFixture keyFixtures[] = {
    [KEY_STRING] = {"string-int", {"SET $K 10"}},
    {"string-embstr", {"SET $K abc"}},
    {"string-raw", {"SET $K $L"}},
    {"string-empty", {"SET $K \"\""}},
    [KEY_LIST] = {"list-listpack", {"RPUSH $K 1 2 3"}},
    {"list-quicklist", {"RPUSH $K 1 $X 2"}},
    [KEY_SET] = {"set-intset", {"SADD $K 1 2 3"}},
    {"set-listpack", {"SADD $K 1 a b"}},
    {"set-hashtable", {"SADD $K 1 a $L"}},
    [KEY_HASH] = {"hash-listpack", {"HSET $K 1 10 2 abc"}},
    {"hash-hashtable", {"HSET $K 1 10 2 $L"}},
    {"hash-field-ttl", {"HSET $K 1 10 2 abc", "HEXPIRE $K 100000 FIELDS 1 1"}},
    [KEY_ZSET] = {"zset-listpack", {"ZADD $K 1 1 2 2 3 a"}},
    {"zset-skiplist", {"ZADD $K 1 1 2 2 3 $L"}},
    [KEY_GEO] = {"geo", {"GEOADD $K 13.361389 38.115556 1 15.087269 37.502669 2"}},
    [KEY_HLL] = {"hll-sparse", {"PFADD $K a b c"}},
    {"hll-dense", {"PFADD $K a b c", "PFDEBUG TODENSE $K"}},
    [KEY_STREAM] = {"stream", {"XADD $K 1-1 1 10", "XGROUP CREATE $K g 0", "XREADGROUP GROUP g c COUNT 1 STREAMS $K >"}},
    [KEY_PATH_HASH] = {"pathhash", {"PHSET $K a/b FIELDS 1 1 10"}},
    [KEY_MISSING] = {"missing", {NULL}},
    [KEY_EMPTY_NAME] = {"empty-name", {NULL}},
    [KEY_EXPIRED] = {"expired", {NULL}},
};
_Static_assert(sizeof(keyFixtures) / sizeof(keyFixtures[0]) == KEY_KINDS, "keyFixtures and KeyKind disagree");

/* ---------------------------------------------------------------------------
 * Baseline values
 * ------------------------------------------------------------------------- */

/* A valid value for each argument, looked up by command and argument name. The first match wins.
 * COMMAND DOCS doesn't say which values are valid, so an argument that isn't listed gets the
 * default of its type. */
#define NUMERIC 1 /* Documented as a string but parsed as a number, so it gets the numeric edges too. */
#define PRESENT 2 /* Documented as optional, but the call isn't valid without it. */

typedef struct {
    const char *command; /* Glob on the full command name. */
    const char *arg;
    const char *value;
    int flags;
} BaselineValue;

static const BaselineValue baselineValues[] = {
    /* Integers. The default is 1. */
    {"BIT*", "start", "0", 0},
    {"CLUSTER *", "slot", "0", 0},
    {"CLUSTER *", "*-slot", "0", 0},
    {"ACL GENPASS", "bits", "64", 0},
    {"HELLO", "protover", "3", 0},
    {"LOLWUT", "version", "5", 0},
    {"SWAPDB", "index1", "0", 0},
    {"XREAD*", "milliseconds", "10", 0},
    {"*", "cursor", "0", NUMERIC},
    {"*", "start-slot", "0", 0},
    {"*", "index", "0", 0},
    {"*", "len", "0", 0},
    {"WAITAOF", "numlocal", "0", 0},
    {"*", "milliseconds", "100000", 0},
    {"*", "seconds", "100000", 0},
    {"*", "ex", "100000", 0},
    {"*", "px", "100000", 0},
    {"RESTORE*", "ttl", "0", 0},
    {"B*", "timeout", "0.01", 0},
    {"*", "timeout", "10", 0},
    {"XREVRANGE", "start", "-", NUMERIC},
    {"XREVRANGE", "end", "+", NUMERIC},
    {"X*RANGE", "start", "-", NUMERIC},
    {"X*RANGE", "end", "+", NUMERIC},
    {"XPENDING", "start", "-", NUMERIC},
    {"XPENDING", "end", "+", NUMERIC},
    {"XAUTOCLAIM", "start", "0-0", NUMERIC},
    {"ZRANGE*", "start", "0", NUMERIC},
    {"ZRANGE*", "stop", "-1", NUMERIC},
    {"ZRANGESTORE", "min", "0", NUMERIC},
    {"ZRANGESTORE", "max", "-1", NUMERIC},
    {"Z*LEX*", "min", "-", NUMERIC},
    {"Z*LEX*", "max", "+", NUMERIC},
    {"Z*SCORE*", "min", "0", 0},
    {"ZCOUNT", "min", "0", 0},
    {"Z*", "max", "10", 0},
    {"*", "start", "0", 0},
    {"*", "stop", "-1", 0},
    {"*", "end", "-1", 0},
    {"*", "longitude", "13.3", 0},
    {"*", "latitude", "38.1", 0},
    {"*", "radius", "100", 0},
    {"INCREX", "lowerbound", "0", NUMERIC},
    {"INCREX", "upperbound", "100", NUMERIC},
    {"*", "threshold", "1", NUMERIC},
    {"GEOSEARCH*", "from", "", PRESENT},
    {"BITFIELD*", "encoding", "u8", 0},
    /* Stream IDs, groups and consumers. */
    {"XADD", "id", "100-1", NUMERIC},
    {"XREAD", "id", "0", NUMERIC},
    {"XREADGROUP", "id", ">", NUMERIC},
    {"XGROUP *", "id", "0", NUMERIC},
    {"X*", "id", "1-1", NUMERIC},
    {"X*", "last-id", "100-1", NUMERIC},
    {"X*", "lastid", "1-1", NUMERIC},
    {"X*", "max-deleted-id", "1-1", NUMERIC},
    {"X*", "min-idle-time", "0", NUMERIC},
    {"XGROUP CREATE", "group", "g2", 0},
    {"X*", "group", "g", 0},
    {"X*", "consumer", "c", 0},
    /* Members and fields that exist in the fixtures. */
    {"*", "member2", "2", 0},
    {"*", "member*", "1", 0},
    {"*", "element", "1", 0},
    {"*", "pivot", "1", 0},
    {"*", "field", "1", 0},
    {"SETRANGE", "value", "abc", 0},
    {"MODULE LOADEX", "value", "yes", 0},
    {"SETBIT", "value", "1", 0},
    {"*", "value", "10", 0},
    {"*", "comparison-value", "10", 0},
    {"PH*", "path", "a/b", 0},
    {"PH*", "prefix", "a", 0},
    {"PH*", "query", "a/b", 0},
    /* Scripts and functions, see commandSetup. */
    {"EVAL*", "sha1", "e0e1f9fabfc9d4800c877a703b823ac0578ff8db", 0}, /* SHA1 of "return 1". */
    {"SCRIPT *", "sha1", "e0e1f9fabfc9d4800c877a703b823ac0578ff8db", 0},
    {"*", "script", "return 1", 0},
    {"FCALL*", "function", "fuzzfunc", 0},
    {"FUNCTION LOAD", "function-code", "#!lua name=fuzzlib2\nserver.register_function('fuzzfunc2', function(keys, args) return 1 end)", 0},
    {"FUNCTION *", "library-name*", "fuzzlib", 0},
    /* Users, clients and addresses. */
    {"AUTH", "username", "default", PRESENT},
    {"HELLO", "username", "default", 0},
    {"CLIENT *", "*username", "default", 0},
    {"*", "*username", "fuzzuser", 0},
    {"*", "rolename", "fuzzrole", 0},
    {"ACL *", "rule", "+get", 0},
    {"ACL DRYRUN", "command", "GET", 0},
    {"ACL DRYRUN", "arg", "k", PRESENT},
    {"COMMAND GETKEYS*", "command", "GET", 0},
    {"COMMAND GETKEYS*", "arg", "k", PRESENT},
    {"LATENCY HISTOGRAM", "command", "get", 0},
    {"COMMAND *", "command-name", "get", 0},
    {"*", "category", "string", 0},
    {"CLIENT *", "*capa", "r", 0},
    {"CLIENT CAPA", "capability", "redirect", 0},
    {"CLIENT *", "*flags", "N", 0},
    {"CLIENT *", "*addr", "127.0.0.1:1", 0},
    {"CLIENT KILL", "old-format", "127.0.0.1:1", 0},
    {"*", "*ip", "127.0.0.1", 0},
    {"*", "host", "127.0.0.1", 0},
    /* Everything else. */
    {"INFO", "section", "server", 0},
    {"CONFIG *", "parameter", "maxmemory", 0},
    {"CONFIG *", "pattern", "maxmemory", 0},
    {"LATENCY *", "event", "command", 0},
    {"PFDEBUG", "subcommand", "ENCODING", 0},
    {"CLUSTER SLOT-STATS", "metric", "key-count", 0},
    {"*", "type", "string", 0},
    {NULL, NULL, NULL, 0}};

/* Some arguments are valid only together with another one. A case whose name matches also gets 'arg',
 * with this value or, for a oneof, this branch. An empty value leaves 'arg' out instead. */
static const struct {
    const char *name;
    const char *arg;
    const char *value;
} companions[] = {
    {"ZRANGE*/limit/*", "sortby", "byscore"},
    {"ZRANGE*/sortby/*bylex*", "start", "-"},
    {"ZRANGE*/sortby/*bylex*", "stop", "+"},
    {"ZRANGE*/sortby/*bylex*", "min", "-"},
    {"ZRANGE*/sortby/*bylex*", "max", "+"},
    {"X*/trim/count/*", "operator", "approximately"},
    {"GEOSEARCH*/by/*polygon*", "from", ""},
    {"INCREX*/enx/*", "expiration", "ex"},
    {NULL, NULL, NULL}};

#define LOAD_LIBRARY "FUNCTION LOAD REPLACE \"#!lua name=fuzzlib\\nserver.register_function{function_name='fuzzfunc', callback=function(keys, args) return 1 end, flags={'no-writes'}}\""

/* Commands to run before a case, for state that isn't a key. */
static const struct {
    const char *command;
    const char *setup;
} commandSetup[] = {
    {"EVALSHA*", "SCRIPT LOAD \"return 1\""},
    {"SCRIPT SHOW", "SCRIPT LOAD \"return 1\""},
    {"FCALL*", LOAD_LIBRARY},
    {"FUNCTION *", "FUNCTION FLUSH"},
    {"FUNCTION [^R]*", LOAD_LIBRARY}, /* FUNCTION RESTORE fails if the library exists. */
    {"ACL *", "ACL SETUSER fuzzuser reset on nopass allkeys +@all"},
    {"ACL *ROLE", "ACL SETROLE fuzzrole +get"},
    {NULL, NULL}};

/* Commands that need a different key than their group suggests. */
static const struct {
    const char *command;
    const char *arg;
    KeyKind kind;
} keyOverrides[] = {
    {"RESTORE*", "key", KEY_MISSING},
    {"SETNX", "key", KEY_MISSING},
    {"MSETNX", "key", KEY_MISSING},
    {"PFMERGE", "destkey", KEY_HLL},
    {"SORT*", "key", KEY_LIST},
    {"*", "dest*", KEY_MISSING},
    {"*", "dst", KEY_MISSING},
    {"*", "newkey", KEY_MISSING},
    {"*", "store*key", KEY_MISSING},
    {NULL, NULL, 0}};

/* Cases that would break the run or that fail by design. Commands that would break it in any mode are
 * already gone, see shouldFilterCommand(). */
static const char *excludedCases[] = {
    /* The node stops serving its slots. */
    "CLUSTER|RESET/*",
    "CLUSTER|FLUSHSLOTS/*",
    "CLUSTER|DELSLOTS/*",
    "CLUSTER|DELSLOTSRANGE/*",
    /* The replica takes over from the primary. */
    "CLUSTER|FAILOVER/*",
    /* PFCOUNT caches the result in the key, also on a replica. */
    "PFCOUNT/*@replica",
    /* The result is outside the range of a double, which RESP3 clients can't parse. */
    "INCREX/increment/float/1e309@resp3",
    NULL};

/* ---------------------------------------------------------------------------
 * Cases
 * ------------------------------------------------------------------------- */

/* Commands whose baseline is an error because it needs a server state that the run doesn't set up. */
static const char *expectedBaselineErrors[] = {
    "ACL SAVE",
    "CLIENT CACHING",
    "CLIENT IMPORT-SOURCE",
    "CLIENT KILL",
    "CLUSTER ADDSLOTS",
    "CLUSTER ADDSLOTSRANGE",
    "CLUSTER CANCELSLOTMIGRATIONS",
    "CLUSTER FORGET",
    "CLUSTER MIGRATESLOTS",
    "CLUSTER SET-CONFIG-EPOCH",
    "CLUSTER SETSLOT",
    "CLUSTER SYNCSLOTS",
    "DISCARD",
    "FUNCTION KILL",
    "LATENCY GRAPH",
    "MIGRATE",
    "MODULE *",
    "OBJECT FREQ",
    "SCRIPT KILL",
    "SWAPDB",
    NULL};

typedef enum {
    CTX_RESP2,
    CTX_RESP3,
    CTX_MULTI,
    CTX_EVAL,
    CTX_NOKEYS,    /* A user that can't access any key. */
    CTX_NOCOMMAND, /* A user that can't run this command. */
    CTX_OOM,
    CTX_REPLICA,
    CTX_CROSSSLOT,
    CTX_COUNT
} CaseContext;

static const char *contextNames[] = {"resp2", "resp3", "multi", "eval", "nokeys", "nocommand", "oom", "replica", "crossslot"};

typedef enum {
    VAR_BASELINE,
    VAR_ARITY,      /* 'index' is argc. */
    VAR_SAME_KEY,   /* Every key argument is the same key. */
    VAR_VALUE,      /* 'value' replaces the argument. */
    VAR_KEY,        /* 'index' is the KeyKind. */
    VAR_SECOND_KEY, /* A valid key followed by a key of KeyKind 'index'. */
    VAR_REPEATED,   /* A multiple argument with the same item twice. */
    VAR_PRESENT,    /* An optional argument is given. */
    VAR_PAIR,       /* Two optional arguments, 'target' and 'other', are given. */
    VAR_TWICE,
    VAR_TWICE_VALUE,  /* The optional argument 'other' is given twice, the second time with 'value'. */
    VAR_TWICE_BRANCH, /* The same, but the second time with branch 'index'. */
    VAR_MIXED_CASE,   /* The token in mixed case. */
    VAR_BRANCH,       /* Branch 'index' of a oneof. */
    VAR_TWO_BRANCHES,
    VAR_NO_BRANCH,
    VAR_ZERO_ITEMS,
    VAR_MANY_ITEMS,
    VAR_COUNT_TOO_BIG, /* numkeys is one more than the number of keys given. */
    VAR_PARTIAL_BLOCK, /* Only the first 'index' arguments of a block. */
} VariantType;

typedef struct {
    sds name;                      /* Without the context. */
    const CommandArgument *target; /* The argument that changes, NULL when it's the whole command. */
    const CommandArgument *other;  /* The second argument of some variants, or NULL. */
    VariantType type;
    int index;
    const EdgeValue *value;
} FuzzCase;

typedef struct {
    int case_index;
    CaseContext context;
} CaseRun;

typedef struct {
    sds name;
    KeyKind kind;
    KeyKind right_kind; /* What the command expects, for KEY_EXPIRED. */
} CaseKey;

/* A generated command and the keys it needs. */
typedef struct {
    const CommandEntry *entry;
    const FuzzCase *fc;
    CaseContext context;
    int case_index;
    FuzzerCommand *cmd;
    CaseKey keys[MANY_ITEMS + 8];
    int key_count;
    int counter_pos;   /* Position of a numkeys style argument waiting for its count, or 0. */
    int counter_extra; /* Added to that count. */
    int second;        /* Whether 'other' is being added for the second time. */
} Build;

/* A connection for cases, or for the commands that set up and check them. */
typedef struct {
    const char *host;
    int port;
    valkeyContext *ctx;
    long long id;
    int timed_out; /* Whether the last failure was a timeout. */
} Conn;

static struct {
    cliSSLconfig *ssl;
    int verbose;
    const char *select;
    sds *skip;
    int skip_count;
    int cluster;
    int has_replica;
    Conn primary, primary_ctl, replica, replica_ctl;
    sds dump_payload;
    sds function_payload;
    sds node_id;
    /* The command being tested. */
    const CommandEntry *entry;
    FuzzCase *cases;
    int case_count, case_size;
    /* Results. */
    int quiet; /* Set when cases are run again to find which one broke the digest. */
    long long cases_run;
    long long failures;
    int commands_run;
    int server_down;
} ex;

static int globMatch(const char *pattern, const char *s) {
    return stringmatchlen(pattern, strlen(pattern), s, strlen(s), 1);
}

static long long nowMs(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (long long)tv.tv_sec * 1000 + tv.tv_usec / 1000;
}

/* ---------------------------------------------------------------------------
 * Building a command
 * ------------------------------------------------------------------------- */

static const BaselineValue *findBaselineValue(const CommandEntry *entry, const CommandArgument *arg) {
    for (const BaselineValue *b = baselineValues; b->command; b++) {
        if (globMatch(b->command, entry->fullname) && globMatch(b->arg, arg->name)) return b;
    }
    return NULL;
}

static const char *findCompanion(const FuzzCase *fc, const CommandArgument *arg) {
    for (int i = 0; companions[i].name; i++) {
        if (!strcmp(companions[i].arg, arg->name) && globMatch(companions[i].name, fc->name)) return companions[i].value;
    }
    return NULL;
}

static sds baselineValue(const CommandEntry *entry, const CommandArgument *arg) {
    if (!strcmp(arg->name, "serialized-value")) {
        return sdsdup(strncmp(entry->fullname, "FUNCTION", 8) ? ex.dump_payload : ex.function_payload);
    }
    if (ex.node_id && (!strcmp(arg->name, "node-id") || !strcmp(arg->name, "node") ||
                       !strcmp(arg->name, "importing") || !strcmp(arg->name, "migrating"))) {
        return sdsdup(ex.node_id);
    }
    if (arg->type == ARG_TYPE_UNIX_TIME) {
        return sdsfromlonglong(strstr(arg->name, "milliseconds") ? FAR_FUTURE_SEC * 1000LL : FAR_FUTURE_SEC);
    }
    const BaselineValue *b = findBaselineValue(entry, arg);
    if (b) return sdsnew(b->value);
    switch (arg->type) {
    case ARG_TYPE_INTEGER:
    case ARG_TYPE_DOUBLE: return sdsnew("1");
    case ARG_TYPE_PATTERN: return sdsnew("*");
    default: return sdsnew(arg->name);
    }
}

static KeyKind baselineKeyKind(const CommandEntry *entry, const CommandArgument *arg) {
    for (int i = 0; keyOverrides[i].command; i++) {
        if (globMatch(keyOverrides[i].command, entry->fullname) && globMatch(keyOverrides[i].arg, arg->name)) {
            return keyOverrides[i].kind;
        }
    }
    switch (entry->info.group) {
    case CMD_GROUP_LIST: return KEY_LIST;
    case CMD_GROUP_SET: return KEY_SET;
    case CMD_GROUP_HASH: return KEY_HASH;
    case CMD_GROUP_SORTED_SET: return KEY_ZSET;
    case CMD_GROUP_STREAM: return KEY_STREAM;
    case CMD_GROUP_HYPERLOGLOG: return KEY_HLL;
    case CMD_GROUP_GEO: return KEY_GEO;
    case CMD_GROUP_PATH_HASH: return KEY_PATH_HASH;
    default: return KEY_STRING;
    }
}

/* Arguments like numkeys that hold the number of items in the next multiple argument. */
static int isCounter(const CommandArgument *arg) {
    return arg->type == ARG_TYPE_INTEGER &&
           (!strcmp(arg->name, "numkeys") || !strcmp(arg->name, "numfields") || !strcmp(arg->name, "numids") ||
            !strcmp(arg->name, "num-vertices"));
}

static int containsArg(const CommandArgument *arg, const CommandArgument *target) {
    if (arg == target) return 1;
    for (int i = 0; i < arg->subargCount; i++) {
        if (containsArg(&arg->subargs[i], target)) return 1;
    }
    return 0;
}

/* Whether 'arg' is or contains an argument that this case changes. */
static int isOnPath(const FuzzCase *fc, const CommandArgument *arg) {
    return containsArg(arg, fc->target) || containsArg(arg, fc->other);
}

static void buildKey(Build *b, const CommandArgument *arg, int rep) {
    const FuzzCase *fc = b->fc;
    CaseKey *key = &b->keys[b->key_count];
    int number = b->key_count;
    assert(b->key_count < (int)(sizeof(b->keys) / sizeof(b->keys[0])));

    key->right_kind = baselineKeyKind(b->entry, arg);
    key->kind = key->right_kind;
    if (fc->target == arg) {
        if (fc->type == VAR_KEY) key->kind = fc->index;
        if (fc->type == VAR_SECOND_KEY && rep == 1) key->kind = fc->index;
        if (fc->type == VAR_MANY_ITEMS && rep > 0) key->kind = KEY_MISSING;
    } else if (fc->type == VAR_MANY_ITEMS && rep > 0) {
        key->kind = KEY_MISSING;
    }
    if (fc->type == VAR_REPEATED && containsArg(fc->target, arg)) number -= rep;
    if (fc->type == VAR_SAME_KEY) number = 0;

    if (key->kind == KEY_EMPTY_NAME) {
        key->name = sdsempty();
    } else {
        /* The case number makes the keys of a case its own. The hash tag decides the slot. */
        key->name = sdscatprintf(sdsempty(), "{t%d}%d:%d:%d", b->context == CTX_CROSSSLOT ? number : 0,
                                 b->context, b->case_index, number);
    }
    b->key_count++;
    appendArg(b->cmd, sdsdup(key->name));
}

static sds edgeValueToSds(const EdgeValue *v) {
    if (v->value) return sdsnewlen(v->value, v->len ? v->len : strlen(v->value));
    sds s = sdsnewlen(NULL, v->len);
    memset(s, 'x', v->len);
    return s;
}

/* The value of item number 'rep' of an argument. Items are distinct where that keeps them valid. */
static sds itemValue(const CommandEntry *entry, const FuzzCase *fc, const CommandArgument *arg, int rep) {
    const char *companion = findCompanion(fc, arg);
    if (companion) return sdsnew(companion);
    sds value = baselineValue(entry, arg);
    if (rep == 0 || (fc->type == VAR_REPEATED && containsArg(fc->target, arg))) return value;
    long long number;
    if (string2ll(value, sdslen(value), &number)) {
        sdsfree(value);
        return sdsfromlonglong(number + rep);
    }
    if (arg->type == ARG_TYPE_DOUBLE) {
        /* Longitudes and latitudes, which must stay in range and not be on one line. */
        double coordinate = strtod(value, NULL) + (strcmp(arg->name, "latitude") ? rep : rep * rep) % 5;
        sdsfree(value);
        return sdscatprintf(sdsempty(), "%g", coordinate);
    }
    const BaselineValue *b = findBaselineValue(entry, arg);
    if (arg->type == ARG_TYPE_STRING && !(b && (b->flags & NUMERIC))) {
        value = sdscatprintf(value, "%d", rep);
    }
    return value;
}

/* Set the numkeys style argument that is waiting for the number of items after it. */
static void fillCounter(Build *b, int items) {
    if (b->counter_pos) {
        sdsfree(b->cmd->argv[b->counter_pos]);
        b->cmd->argv[b->counter_pos] = sdsfromlonglong(items + b->counter_extra);
    }
    b->counter_pos = 0;
}

static void buildArg(Build *b, const CommandArgument *arg, int forced, int rep);

static void buildItem(Build *b, const CommandArgument *arg, int rep) {
    const FuzzCase *fc = b->fc;
    int is_target = fc->target == arg;

    if (arg->type == ARG_TYPE_KEY) {
        buildKey(b, arg, rep);
    } else if (arg->type == ARG_TYPE_BLOCK) {
        int count = is_target && fc->type == VAR_PARTIAL_BLOCK ? fc->index : arg->subargCount;
        for (int i = 0; i < count; i++) buildArg(b, &arg->subargs[i], 0, rep);
    } else if (arg->type == ARG_TYPE_ONEOF) {
        if (is_target && fc->type == VAR_NO_BRANCH) return;
        /* The two arguments of a pair may be in different branches, and then both are added. */
        int on_path = 0;
        for (int i = 0; i < arg->subargCount; i++) {
            if (!isOnPath(fc, &arg->subargs[i])) continue;
            buildArg(b, &arg->subargs[i], 1, rep);
            on_path = 1;
        }
        if (on_path) return;
        int branch = 0;
        if (is_target && (fc->type == VAR_BRANCH || (fc->type == VAR_TWICE_BRANCH && b->second))) {
            branch = fc->index;
        } else if (is_target && fc->type == VAR_TWO_BRANCHES) {
            buildArg(b, &arg->subargs[0], 1, rep);
            branch = fc->index;
        } else if (!is_target) {
            const char *companion = findCompanion(fc, arg);
            for (int i = 0; i < arg->subargCount; i++) {
                if (companion && !strcmp(companion, arg->subargs[i].name)) branch = i;
            }
        }
        buildArg(b, &arg->subargs[branch], 1, rep);
    } else if (is_target && (fc->type == VAR_VALUE || (fc->type == VAR_TWICE_VALUE && b->second))) {
        appendArg(b->cmd, edgeValueToSds(fc->value));
    } else {
        if (isCounter(arg)) {
            b->counter_pos = b->cmd->argc;
            b->counter_extra = is_target && fc->type == VAR_COUNT_TOO_BIG ? 1 : 0;
        }
        appendArg(b->cmd, itemValue(b->entry, fc, arg, rep));
    }
}

static void buildToken(Build *b, const CommandArgument *arg) {
    sds token = sdsnew(arg->token);
    if (b->fc->target == arg && b->fc->type == VAR_MIXED_CASE) {
        for (size_t i = 0; i < sdslen(token); i++) token[i] = i % 2 ? toupper(token[i]) : tolower(token[i]);
    }
    appendArg(b->cmd, token);
}

/* Add an argument. An optional argument is added only when 'forced', or when it's on the path to the
 * argument that this case changes. 'rep' is the item number of the enclosing multiple argument. */
static void buildArg(Build *b, const CommandArgument *arg, int forced, int rep) {
    const FuzzCase *fc = b->fc;
    int is_target = fc->target == arg;
    int on_path = isOnPath(fc, arg);
    int multiple = arg->flags & CMD_ARG_MULTIPLE;
    const char *companion = findCompanion(fc, arg);
    if (companion && !*companion) return;
    if ((arg->flags & CMD_ARG_OPTIONAL) && !forced && !on_path && !companion) {
        const BaselineValue *value = findBaselineValue(b->entry, arg);
        if (!value || !(value->flags & PRESENT)) {
            if (multiple) fillCounter(b, 0);
            return;
        }
    }

    int items = 1;
    if (!strcmp(arg->name, "vertices")) items = 3;                                                 /* The smallest polygon. */
    if (globMatch("XREAD*", b->entry->fullname) && !strcmp(arg->name, "id")) items = b->key_count; /* One ID per key. */
    if (is_target && fc->type == VAR_ZERO_ITEMS) items = 0;
    if (is_target && fc->type == VAR_MANY_ITEMS) items = MANY_ITEMS;
    if (is_target && (fc->type == VAR_SECOND_KEY || fc->type == VAR_REPEATED) && items < 2) items = 2;

    int other_twice = fc->other == arg && (fc->type == VAR_TWICE_VALUE || fc->type == VAR_TWICE_BRANCH);
    int times = other_twice || (is_target && fc->type == VAR_TWICE) ? 2 : 1;
    for (int t = 0; t < times; t++) {
        if (other_twice) b->second = t;
        int token_per_item = arg->flags & CMD_ARG_MULTIPLE_TOKEN;
        if (arg->token && !token_per_item) buildToken(b, arg);
        if (arg->type == ARG_TYPE_PURE_TOKEN) continue;
        int counter_pos = b->counter_pos;
        for (int i = 0; i < items; i++) {
            if (arg->token && token_per_item) buildToken(b, arg);
            buildItem(b, arg, multiple ? i : rep);
        }
        if (multiple) {
            b->counter_pos = counter_pos;
            fillCounter(b, items);
        }
    }
}

static void buildCase(Build *b, const FuzzCase *fc, int case_index, CaseContext context) {
    b->entry = ex.entry;
    b->fc = fc;
    b->case_index = case_index;
    b->context = context;
    b->cmd = allocCommand();
    b->key_count = 0;
    b->counter_pos = 0;
    b->second = 0;
    for (int i = 0; i < b->entry->argc; i++) appendArg(b->cmd, sdsnew(b->entry->argv[i]));
    for (int i = 0; i < b->entry->info.argCount; i++) buildArg(b, &b->entry->info.args[i], 0, 0);
    if (fc->type == VAR_ARITY) {
        while (b->cmd->argc > fc->index) sdsfree(b->cmd->argv[--b->cmd->argc]);
        while (b->cmd->argc < fc->index) appendArg(b->cmd, sdsnew("x"));
    }
}

static void freeBuild(Build *b) {
    for (int i = 0; i < b->key_count; i++) sdsfree(b->keys[i].name);
    freeCommand(b->cmd);
}

/* The command in a form that can be pasted into valkey-cli, unless something had to be cut. */
static sds describeCommand(const FuzzerCommand *cmd) {
    sds s = sdsempty();
    for (int i = 0; i < cmd->argc; i++) {
        if (i == 40) {
            s = sdscatprintf(s, " ...(%d arguments)", cmd->argc);
            break;
        }
        if (i) s = sdscat(s, " ");
        size_t len = sdslen(cmd->argv[i]);
        s = sdscatrepr(s, cmd->argv[i], len > 256 ? 32 : len);
        if (len > 256) s = sdscatprintf(s, "...(%zu bytes)", len);
    }
    return s;
}

/* ---------------------------------------------------------------------------
 * Enumerating the cases of a command
 * ------------------------------------------------------------------------- */

static FuzzCase *addCase(const char *path, const CommandArgument *target, VariantType type, int index, const EdgeValue *value, const char *format, ...) {
    if (ex.case_count == ex.case_size) {
        ex.case_size = ex.case_size ? ex.case_size * 2 : 256;
        ex.cases = zrealloc(ex.cases, sizeof(FuzzCase) * ex.case_size);
    }
    FuzzCase *fc = &ex.cases[ex.case_count++];
    fc->target = target;
    fc->other = NULL;
    fc->type = type;
    fc->index = index;
    fc->value = value;
    fc->name = sdsnew(ex.entry->fullname);
    /* Spaces would need quoting on the command line. */
    for (char *p = fc->name; *p; p++) {
        if (*p == ' ') *p = '|';
    }
    fc->name = sdscatprintf(fc->name, "%s/", path);
    va_list ap;
    va_start(ap, format);
    fc->name = sdscatvprintf(fc->name, format, ap);
    va_end(ap);
    return fc;
}

/* 'option' is the optional argument that 'arg' belongs to, or NULL. */
static void addValueCases(const char *path, const CommandArgument *arg, const CommandArgument *option, const EdgeValue *values, const char *prefix) {
    for (const EdgeValue *v = values; v->name; v++) {
        addCase(path, arg, VAR_VALUE, 0, v, "%s%s", prefix, v->name);
        if (option) addCase(path, arg, VAR_TWICE_VALUE, 0, v, "twice-%s%s", prefix, v->name)->other = option;
    }
}

/* Whether a token is always sent with this argument. */
static int hasToken(const CommandArgument *arg) {
    if (arg->token) return 1;
    int subargs_with_token = 0;
    for (int i = 0; i < arg->subargCount; i++) {
        if (!(arg->subargs[i].flags & CMD_ARG_OPTIONAL) && hasToken(&arg->subargs[i])) subargs_with_token++;
    }
    return arg->type == ARG_TYPE_ONEOF ? subargs_with_token == arg->subargCount : subargs_with_token > 0;
}

static void addArgCases(const char *parent_path, const CommandArgument *arg, const CommandArgument *option) {
    sds path = sdscatprintf(sdsempty(), "%s/%s", parent_path, arg->name);

    if (arg->flags & CMD_ARG_OPTIONAL) {
        /* A second positional argument isn't the same option again. */
        option = hasToken(arg) ? arg : NULL;
        addCase(path, arg, VAR_PRESENT, 0, NULL, "present");
        addCase(path, arg, VAR_TWICE, 0, NULL, "twice");
    }
    if (arg->token) addCase(path, arg, VAR_MIXED_CASE, 0, NULL, "mixed-case");
    if (arg->flags & CMD_ARG_MULTIPLE) {
        addCase(path, arg, VAR_ZERO_ITEMS, 0, NULL, "zero-items");
        addCase(path, arg, VAR_MANY_ITEMS, 0, NULL, "many-items");
        addCase(path, arg, VAR_REPEATED, 0, NULL, "repeated");
    }

    switch (arg->type) {
    case ARG_TYPE_INTEGER:
        addValueCases(path, arg, option, integerValues, "");
        if (isCounter(arg)) addCase(path, arg, VAR_COUNT_TOO_BIG, 0, NULL, "more-than-given");
        break;
    case ARG_TYPE_DOUBLE: addValueCases(path, arg, option, doubleValues, ""); break;
    case ARG_TYPE_UNIX_TIME: addValueCases(path, arg, option, unixTimeValues, ""); break;
    case ARG_TYPE_PATTERN: addValueCases(path, arg, option, patternValues, ""); break;
    case ARG_TYPE_STRING: {
        const BaselineValue *b = findBaselineValue(ex.entry, arg);
        addValueCases(path, arg, option, stringValues, "");
        if (b && (b->flags & NUMERIC)) {
            addValueCases(path, arg, option, integerValues, "integer-");
            addValueCases(path, arg, option, doubleValues, "double-");
        }
        for (int i = 0; syntaxValues[i].command; i++) {
            if (globMatch(syntaxValues[i].command, ex.entry->fullname) && !strcmp(syntaxValues[i].arg, arg->name)) {
                addValueCases(path, arg, option, syntaxValues[i].values, "");
            }
        }
        break;
    }
    case ARG_TYPE_KEY:
        for (int i = 0; i < KEY_KINDS; i++) addCase(path, arg, VAR_KEY, i, NULL, "%s", keyFixtures[i].name);
        if (arg->flags & CMD_ARG_MULTIPLE) {
            for (int i = 0; i < KEY_KINDS; i++) addCase(path, arg, VAR_SECOND_KEY, i, NULL, "second-%s", keyFixtures[i].name);
        }
        break;
    case ARG_TYPE_ONEOF:
        for (int i = 0; i < arg->subargCount; i++) addCase(path, arg, VAR_BRANCH, i, NULL, "only-%s", arg->subargs[i].name);
        for (int i = 1; i < arg->subargCount; i++) {
            addCase(path, arg, VAR_TWO_BRANCHES, i, NULL, "%s-and-%s", arg->subargs[0].name, arg->subargs[i].name);
        }
        for (int i = 1; option && i < arg->subargCount; i++) {
            addCase(path, arg, VAR_TWICE_BRANCH, i, NULL, "twice-%s", arg->subargs[i].name)->other = option;
        }
        addCase(path, arg, VAR_NO_BRANCH, 0, NULL, "none");
        break;
    case ARG_TYPE_BLOCK:
        for (int i = 1; i < arg->subargCount; i++) addCase(path, arg, VAR_PARTIAL_BLOCK, i, NULL, "first-%d", i);
        break;
    default: break;
    }
    for (int i = 0; i < arg->subargCount; i++) addArgCases(path, &arg->subargs[i], option);
    sdsfree(path);
}

typedef struct {
    sds path;
    const CommandArgument *arg;
} Option;

/* Collect the optional arguments. Each branch of an optional oneof counts as one, like NX and XX,
 * unless the oneof has its own token, like TYPE. */
static void collectOptions(const char *parent_path, const CommandArgument *arg, int is_branch, Option **options, int *count) {
    sds path = sdscatprintf(sdsempty(), "%s/%s", parent_path, arg->name);
    int is_option = is_branch || (arg->flags & CMD_ARG_OPTIONAL);
    int branches = arg->type == ARG_TYPE_ONEOF && !arg->token;
    if (is_option && !branches) {
        *options = zrealloc(*options, sizeof(Option) * (*count + 1));
        (*options)[*count].path = sdsdup(path);
        (*options)[(*count)++].arg = arg;
    }
    for (int i = 0; i < arg->subargCount; i++) {
        collectOptions(path, &arg->subargs[i], is_option && branches, options, count);
    }
    sdsfree(path);
}

static void addPairCases(const CommandEntry *entry) {
    Option *options = NULL;
    int count = 0;
    for (int i = 0; i < entry->info.argCount; i++) collectOptions("", &entry->info.args[i], 0, &options, &count);
    for (int i = 0; i < count; i++) {
        for (int j = i + 1; j < count; j++) {
            if (containsArg(options[i].arg, options[j].arg)) continue; /* The second one implies the first. */
            sds path = sdscatprintf(sdsempty(), "%s/with%s", options[i].path, options[j].path);
            addCase(path, options[i].arg, VAR_PAIR, 0, NULL, "present")->other = options[j].arg;
            sdsfree(path);
        }
    }
    for (int i = 0; i < count; i++) sdsfree(options[i].path);
    zfree(options);
}

/* Changing two arguments or repeating an item can give the same command as another case, for example
 * when the second value of an option is its baseline value. */
static void removeDuplicateCases(void) {
    uint64_t *hashes = zmalloc(sizeof(uint64_t) * ex.case_count);
    int kept = 0;
    for (int i = 0; i < ex.case_count; i++) {
        Build b;
        buildCase(&b, &ex.cases[i], 0, CTX_RESP2);
        uint64_t hash = 0;
        for (int j = 0; j < b.cmd->argc; j++) hash = hash * 31 + dictGenHashFunction(b.cmd->argv[j], sdslen(b.cmd->argv[j]));
        for (int j = 0; j < b.key_count; j++) hash = hash * 31 + b.keys[j].kind;
        freeBuild(&b);

        int may_repeat = ex.cases[i].other || ex.cases[i].type == VAR_REPEATED;
        int duplicate = 0;
        for (int j = 0; j < kept && may_repeat && !duplicate; j++) duplicate = hashes[j] == hash;
        if (duplicate) {
            sdsfree(ex.cases[i].name);
            continue;
        }
        hashes[kept] = hash;
        ex.cases[kept++] = ex.cases[i];
    }
    ex.case_count = kept;
    zfree(hashes);
}

static void enumerateCases(const CommandEntry *entry) {
    ex.entry = entry;
    addCase("", NULL, VAR_BASELINE, 0, NULL, "baseline");
    for (int argc = 1; argc <= abs(entry->arity) + 2; argc++) addCase("", NULL, VAR_ARITY, argc, NULL, "argc-%d", argc);
    Build b;
    buildCase(&b, &ex.cases[0], 0, CTX_RESP2);
    if (b.key_count > 1) addCase("", NULL, VAR_SAME_KEY, 0, NULL, "same-key");
    freeBuild(&b);
    for (int i = 0; i < entry->info.argCount; i++) addArgCases("", &entry->info.args[i], NULL);
    addPairCases(entry);
    removeDuplicateCases();
}

static void freeCases(void) {
    for (int i = 0; i < ex.case_count; i++) sdsfree(ex.cases[i].name);
    ex.case_count = 0;
}

/* Contexts where the command fails before it looks at its arguments get only the baseline. */
static int caseAppliesToContext(const Build *b) {
    uint64_t flags = b->entry->info.flags;
    int baseline = b->fc->type == VAR_BASELINE;
    switch (b->context) {
    case CTX_MULTI: return baseline || !(flags & CMD_NO_MULTI);
    case CTX_EVAL: return baseline || !(flags & CMD_NOSCRIPT);
    case CTX_NOKEYS: return baseline || b->key_count > 0;
    case CTX_NOCOMMAND: return baseline && !(flags & CMD_NO_AUTH);
    case CTX_OOM: return baseline || (flags & CMD_DENYOOM);
    case CTX_REPLICA: return ex.has_replica && (baseline || !(flags & CMD_WRITE));
    case CTX_CROSSSLOT: return ex.cluster && b->key_count > 1;
    default: return 1;
    }
}

static int isSelected(const char *id) {
    for (int i = 0; excludedCases[i]; i++) {
        if (globMatch(excludedCases[i], id)) return 0;
    }
    if (ex.select && !globMatch(ex.select, id)) return 0;
    for (int i = 0; i < ex.skip_count; i++) {
        if (globMatch(ex.skip[i], id)) return 0;
    }
    return 1;
}

/* ---------------------------------------------------------------------------
 * Connections
 * ------------------------------------------------------------------------- */

static void disconnect(Conn *conn) {
    if (conn->ctx) valkeyFree(conn->ctx);
    conn->ctx = NULL;
}

static int isTimeout(const valkeyContext *ctx) {
    return ctx && (ctx->err == VALKEY_ERR_TIMEOUT || (ctx->err == VALKEY_ERR_IO && (errno == EAGAIN || errno == ETIMEDOUT)));
}

static int ensureConnected(Conn *conn) {
    if (conn->ctx) return 1;
    conn->timed_out = 0;
    struct timeval timeout = {SERVER_TIMEOUT_SEC, 0};
    valkeyOptions options = {0};
    VALKEY_OPTIONS_SET_TCP(&options, conn->host, conn->port);
    options.connect_timeout = &timeout;
    options.command_timeout = &timeout;
    options.options |= VALKEY_OPT_NO_PUSH_AUTOFREE; /* Return push messages from valkeyGetReply(). */
    conn->ctx = valkeyConnectWithOptions(&options);
    const char *tls_error = NULL;
    if (!conn->ctx || conn->ctx->err ||
        (ex.ssl && cliSecureConnection(conn->ctx, *ex.ssl, &tls_error) != VALKEY_OK)) {
        disconnect(conn);
        return 0;
    }
    /* A server that is writing a crash report still accepts connections, so wait for a reply. */
    valkeyReply *reply = valkeyCommand(conn->ctx, "CLIENT ID");
    if (!reply || reply->type != VALKEY_REPLY_INTEGER) {
        conn->timed_out = isTimeout(conn->ctx);
        if (reply) freeReplyObject(reply);
        disconnect(conn);
        return 0;
    }
    conn->id = reply->integer;
    freeReplyObject(reply);
    return 1;
}

/* Run a setup command and return its reply, or NULL if the server is down. The connection may have
 * been closed by a CLIENT KILL case, so try twice. */
static valkeyReply *vcontrol(Conn *conn, const char *format, va_list ap) {
    for (int i = 0; i < 2; i++) {
        if (!ensureConnected(conn)) return NULL;
        va_list copy;
        va_copy(copy, ap);
        valkeyReply *reply = valkeyvCommand(conn->ctx, format, copy);
        va_end(copy);
        if (reply) return reply;
        conn->timed_out = isTimeout(conn->ctx);
        disconnect(conn);
        if (conn->timed_out) return NULL;
    }
    return NULL;
}

static valkeyReply *control(Conn *conn, const char *format, ...) {
    va_list ap;
    va_start(ap, format);
    valkeyReply *reply = vcontrol(conn, format, ap);
    va_end(ap);
    return reply;
}

/* Run a setup command that must succeed. */
static int controlOk(Conn *conn, const char *format, ...) {
    va_list ap;
    va_start(ap, format);
    valkeyReply *reply = vcontrol(conn, format, ap);
    va_end(ap);
    if (!reply) return 0;
    int ok = reply->type != VALKEY_REPLY_ERROR;
    if (!ok) printf("Setup command '%s' failed: %s\n", format, reply->str);
    freeReplyObject(reply);
    return ok;
}

static sds controlString(Conn *conn, const char *command) {
    valkeyReply *reply = control(conn, command);
    sds s = NULL;
    if (reply && reply->str && reply->type != VALKEY_REPLY_ERROR) s = sdsnewlen(reply->str, reply->len);
    if (reply) freeReplyObject(reply);
    return s;
}

/* ---------------------------------------------------------------------------
 * Running a case
 * ------------------------------------------------------------------------- */

static void reportFailure(const char *oracle, const char *id, const FuzzerCommand *cmd, const char *detail) {
    if (ex.quiet && strcmp(oracle, "crash") && strcmp(oracle, "hang")) return;
    ex.failures++;
    printf("FAIL [%s] %s\n", oracle, id);
    if (cmd) {
        sds s = describeCommand(cmd);
        printf("  command: %s\n", s);
        sdsfree(s);
    }
    printf("  %s\n", detail);
    fflush(stdout);
}

static int sendCommand(Conn *conn, const FuzzerCommand *cmd) {
    size_t *lens = zmalloc(sizeof(size_t) * cmd->argc);
    for (int i = 0; i < cmd->argc; i++) lens[i] = sdslen(cmd->argv[i]);
    int ret = valkeyAppendCommandArgv(conn->ctx, cmd->argc, (const char **)cmd->argv, lens);
    zfree(lens);
    return ret == VALKEY_OK;
}

/* Queue a fixture or setup command written as text, expanding $K, $L and $X. */
static void sendTemplate(Conn *conn, const char *template, sds key) {
    int argc;
    sds *argv = sdssplitargs(template, &argc);
    assert(argv);
    FuzzerCommand *cmd = allocCommand();
    for (int i = 0; i < argc; i++) {
        sds arg = argv[i];
        if (!strcmp(arg, "$K")) {
            arg = sdscpylen(arg, key, sdslen(key));
        } else if (!strcmp(arg, "$L") || !strcmp(arg, "$X")) {
            size_t len = arg[1] == 'L' ? 100 : 9000;
            arg = sdsgrowzero(arg, len);
            memset(arg, 'v', len);
        }
        appendArg(cmd, arg);
    }
    sendCommand(conn, cmd);
    freeCommand(cmd);
    zfree(argv);
}

/* Read the replies of queued setup commands. Returns 0 if the server went away. */
static int drainSetup(Conn *conn, int count, const char *id) {
    for (int i = 0; i < count; i++) {
        valkeyReply *reply = NULL;
        if (valkeyGetReply(conn->ctx, (void **)&reply) != VALKEY_OK) return 0;
        if (reply->type == VALKEY_REPLY_ERROR) {
            sds detail = sdscatprintf(sdsempty(), "A setup command failed: %s", reply->str);
            reportFailure("setup", id, NULL, detail);
            sdsfree(detail);
        }
        freeReplyObject(reply);
    }
    return 1;
}

/* Create the keys and other state that a case needs. */
static int setupCase(const Build *b, const char *id) {
    Conn *conn = &ex.primary_ctl;
    int queued = 0, expired = 0;
    if (!ensureConnected(conn)) return 0;
    for (int i = 0; commandSetup[i].command; i++) {
        if (globMatch(commandSetup[i].command, b->entry->fullname)) {
            sendTemplate(conn, commandSetup[i].setup, NULL);
            queued++;
        }
    }
    for (int i = 0; i < b->key_count; i++) {
        const CaseKey *key = &b->keys[i];
        KeyKind kind = key->kind;
        /* The same key again. */
        if (i > 0 && (!sdscmp(key->name, b->keys[0].name) || !sdscmp(key->name, b->keys[i - 1].name))) continue;
        if (kind == KEY_EMPTY_NAME || kind == KEY_EXPIRED) {
            kind = key->right_kind == KEY_MISSING ? KEY_STRING : key->right_kind;
        }
        if (key->kind == KEY_EMPTY_NAME) {
            /* The only key that cases share. */
            sendTemplate(conn, "DEL $K", key->name);
            queued++;
        }
        for (int j = 0; j < 3 && keyFixtures[kind].setup[j]; j++) {
            sendTemplate(conn, keyFixtures[kind].setup[j], key->name);
            queued++;
        }
        if (key->kind == KEY_EXPIRED) {
            sendTemplate(conn, "PEXPIRE $K 1", key->name);
            queued++;
            expired = 1;
        }
    }
    if (!drainSetup(conn, queued, id)) {
        disconnect(conn);
        return 0;
    }
    if (expired) usleep(2000);
    if (b->context == CTX_OOM && !controlOk(conn, "CONFIG SET maxmemory 1")) return 0;
    if (b->context == CTX_REPLICA && queued) {
        valkeyReply *reply = control(conn, "WAIT 1 %d", REPLICA_ACK_MS);
        if (!reply) return 0;
        if (reply->type != VALKEY_REPLY_INTEGER || reply->integer < 1) {
            reportFailure("setup", id, NULL, "The replica did not catch up.");
        }
        freeReplyObject(reply);
    }
    return 1;
}

/* Send whatever is queued on the connection. */
static int flushConn(Conn *conn) {
    int done = 0;
    while (!done) {
        if (valkeyBufferWrite(conn->ctx, &done) != VALKEY_OK) return 0;
    }
    return 1;
}

typedef enum {
    READ_OK,
    READ_CLOSED,    /* The connection is gone. */
    READ_MALFORMED, /* Not RESP. */
    READ_NO_REPLY,  /* The server is alive but the reply never completes. */
    READ_HUNG       /* The server doesn't answer on any connection. */
} ReadResult;

/* Read one reply. A client that is blocked is unblocked, and '*blocked' is set. */
static ReadResult readReply(Conn *conn, Conn *ctl, valkeyReply **reply, int *blocked) {
    long long start = nowMs();
    while (1) {
        *reply = NULL;
        if (valkeyGetReplyFromReader(conn->ctx, (void **)reply) != VALKEY_OK) return READ_MALFORMED;
        if (*reply) return READ_OK;

        struct pollfd pfd = {.fd = conn->ctx->fd, .events = POLLIN};
        if (poll(&pfd, 1, BLOCKED_POLL_MS) > 0) {
            if (valkeyBufferRead(conn->ctx) != VALKEY_OK) return READ_CLOSED;
            continue;
        }

        /* Nothing to read. This waits until the server answers, so afterwards it's not busy. */
        valkeyReply *info = control(ctl, "CLIENT LIST ID %lld", conn->id);
        if (!info) return ctl->timed_out ? READ_HUNG : READ_CLOSED;
        char *flags = info->str ? strstr(info->str, " flags=") : NULL;
        int is_blocked = flags && memchr(flags + 7, 'b', strcspn(flags + 7, " "));
        freeReplyObject(info);
        if (is_blocked) {
            *blocked = 1;
            if (!controlOk(ctl, "CLIENT UNBLOCK %lld", conn->id)) return ctl->timed_out ? READ_HUNG : READ_CLOSED;
        } else if (nowMs() - start > NO_REPLY_MS) {
            return poll(&pfd, 1, 0) > 0 ? READ_OK : READ_NO_REPLY;
        }
    }
}

/* RESP3 types must not be sent to a RESP2 client. */
static int hasResp3Type(const valkeyReply *reply) {
    switch (reply->type) {
    case VALKEY_REPLY_STRING:
    case VALKEY_REPLY_INTEGER:
    case VALKEY_REPLY_NIL:
    case VALKEY_REPLY_STATUS:
    case VALKEY_REPLY_ERROR: return 0;
    case VALKEY_REPLY_ARRAY:
        for (size_t i = 0; i < reply->elements; i++) {
            if (hasResp3Type(reply->element[i])) return 1;
        }
        return 0;
    default: return 1;
    }
}

/* The reply to PING <token>, which is an array while the client is subscribed. */
static int isTokenReply(const valkeyReply *reply, const char *token) {
    if (reply->type == VALKEY_REPLY_ARRAY && reply->elements == 2) reply = reply->element[1];
    return reply->type == VALKEY_REPLY_STRING && !strcmp(reply->str, token);
}

/* Queue the commands that put the connection in the right state. Returns how many. */
static int queueContext(Conn *conn, const Build *b) {
    int queued = 1;
    sendTemplate(conn, "RESET", NULL);
    if (b->context == CTX_RESP3) {
        sendTemplate(conn, "HELLO 3", NULL);
        queued++;
    } else if (b->context == CTX_NOKEYS) {
        sendTemplate(conn, "AUTH fuzz-nokeys x", NULL);
        queued++;
    } else if (b->context == CTX_NOCOMMAND) {
        sendTemplate(conn, "AUTH fuzz-nocommand x", NULL);
        queued++;
    } else if (b->context == CTX_REPLICA && ex.cluster) {
        sendTemplate(conn, "READONLY", NULL);
        queued++;
    } else if (b->context == CTX_MULTI) {
        sendTemplate(conn, "MULTI", NULL);
        queued++;
    }
    return queued;
}

/* Send the command of a case. In a script the case becomes the arguments of EVAL. */
static void queueCase(Conn *conn, const Build *b) {
    if (b->context != CTX_EVAL) {
        sendCommand(conn, b->cmd);
        return;
    }
    FuzzerCommand *eval = allocCommand();
    appendArg(eval, sdsnew("EVAL"));
    appendArg(eval, sdsnew("return server.call(unpack(ARGV))"));
    appendArg(eval, sdsnew("0"));
    for (int i = 0; i < b->cmd->argc; i++) appendArg(eval, sdsdup(b->cmd->argv[i]));
    sendCommand(conn, eval);
    freeCommand(eval);
}

/* The start of the error that a valid call must get in this context, or NULL. */
static const char *expectedError(const Build *b) {
    uint64_t flags = b->entry->info.flags;
    if (b->fc->type != VAR_BASELINE) return NULL;
    switch (b->context) {
    case CTX_NOKEYS: return b->key_count ? "NOPERM" : NULL;
    case CTX_NOCOMMAND: return "NOPERM";
    case CTX_OOM: return flags & CMD_DENYOOM ? "OOM" : NULL;
    case CTX_REPLICA:
        if (!(flags & CMD_WRITE)) return NULL;
        return ex.cluster && b->key_count ? "MOVED" : "READONLY";
    case CTX_CROSSSLOT: return "CROSSSLOT";
    default: return NULL;
    }
}

static int isExpectedBaselineError(const CommandEntry *entry) {
    for (int i = 0; expectedBaselineErrors[i]; i++) {
        if (globMatch(expectedBaselineErrors[i], entry->fullname)) return 1;
    }
    return 0;
}

/* Run one case. Returns 0 when the run can't continue. */
static int runCase(int case_index, CaseContext context, int retry) {
    const FuzzCase *fc = &ex.cases[case_index];
    Conn *conn = context == CTX_REPLICA ? &ex.replica : &ex.primary;
    Conn *ctl = context == CTX_REPLICA ? &ex.replica_ctl : &ex.primary_ctl;
    Build b;
    buildCase(&b, fc, case_index, context);
    sds id = sdscatprintf(sdsempty(), "%s@%s", fc->name, contextNames[context]);
    int ok = 1, blocked = 0, slow = 0;

    if (ex.verbose && !ex.quiet) {
        sds s = describeCommand(b.cmd);
        printf("%s: %s\n", id, s);
        fflush(stdout);
        sdsfree(s);
    }
    if (!ex.quiet && !retry) ex.cases_run++;

    /* If the server doesn't answer now, it died after the reply of an earlier case. */
    if (!ensureConnected(conn) || !setupCase(&b, id)) {
        reportFailure("crash", id, NULL, "The server went away before this case. The case before it is the likely cause.");
        ok = 0;
        goto done;
    }
    int queued = queueContext(conn, &b);
    if (!drainSetup(conn, queued, id)) {
        reportFailure("crash", id, NULL, "The server closed the connection while the case was set up.");
        disconnect(conn);
        ok = 0;
        goto done;
    }

    /* A PING follows the case, so an extra or a missing reply shows up right away. */
    char token[64];
    snprintf(token, sizeof(token), "token-%d-%d", case_index, context);
    const char *ping = context == CTX_NOCOMMAND && !strcmp(b.entry->fullname, "PING") ? "ECHO %s" : "PING %s";
    long long start = nowMs();
    queueCase(conn, &b);
    if (context == CTX_MULTI) sendTemplate(conn, "EXEC", NULL);
    valkeyAppendCommand(conn->ctx, ping, token);
    int expected = context == CTX_MULTI ? 2 : 1;
    int replies = 0;
    ReadResult result = flushConn(conn) ? READ_OK : READ_CLOSED;
    while (result == READ_OK) {
        valkeyReply *reply = NULL;
        result = readReply(conn, ctl, &reply, &blocked);
        if (!reply) continue;
        if (isTokenReply(reply, token) && replies >= (globMatch("*SUBSCRIBE", b.entry->fullname) ? 0 : 1)) {
            freeReplyObject(reply);
            break;
        }
        int resp3 = context == CTX_RESP3 || !strcmp(b.entry->fullname, "HELLO");
        if (!resp3 && hasResp3Type(reply)) reportFailure("resp", id, b.cmd, "A RESP2 client got a RESP3 type.");
        if (reply->type == VALKEY_REPLY_PUSH) {
            freeReplyObject(reply);
            continue;
        }
        const char *error = reply->type == VALKEY_REPLY_ERROR ? reply->str : "";
        if (replies == 0 && fc->type == VAR_BASELINE && context == CTX_RESP2 && *error && !isExpectedBaselineError(b.entry)) {
            sds detail = sdscatprintf(sdsempty(), "The baseline must be a valid call, see baselineValues: %s", error);
            reportFailure("baseline", id, b.cmd, detail);
            sdsfree(detail);
        }
        if (ex.verbose && !ex.quiet && replies == 0) printf("  -> %s\n", *error ? error : "ok");
        /* Only the number of arguments is checked before the context. */
        const char *prefix = expectedError(&b);
        if (replies == 0 && prefix && strncmp(error, prefix, strlen(prefix)) && !strstr(error, "wrong number of arguments")) {
            sds detail = sdscatprintf(sdsempty(), "Expected %s but got: %s", prefix, *error ? error : "no error");
            reportFailure("context", id, b.cmd, detail);
            sdsfree(detail);
        }
        replies++;
        freeReplyObject(reply);
    }
    long long elapsed = nowMs() - start;

    if (result == READ_OK) {
        if (replies != expected && !globMatch("*SUBSCRIBE", b.entry->fullname)) {
            sds detail = sdscatprintf(sdsempty(), "Got %d replies instead of %d.", replies, expected);
            reportFailure("resp", id, b.cmd, detail);
            sdsfree(detail);
        }
    } else {
        sds error = sdsnew(conn->ctx->errstr);
        disconnect(conn);
        if (result == READ_MALFORMED) {
            sds detail = sdscatprintf(sdsempty(), "Malformed reply: %s", error);
            reportFailure("resp", id, b.cmd, detail);
            sdsfree(detail);
        } else if (result == READ_NO_REPLY) {
            reportFailure("resp", id, b.cmd, "The reply is missing or incomplete.");
        } else if (result == READ_HUNG) {
            reportFailure("hang", id, b.cmd, "The server doesn't answer any client.");
            ok = 0;
        } else if (!ensureConnected(conn)) {
            reportFailure("crash", id, b.cmd, "The server closed every connection.");
            ok = 0;
        } else if (strcmp(b.entry->fullname, "QUIT") && strcmp(b.entry->fullname, "CLIENT KILL")) {
            reportFailure("disconnect", id, b.cmd, "The server closed the connection.");
        }
        sdsfree(error);
    }
    slow = result == READ_OK && !blocked && elapsed > SLOW_CASE_MS;
    if (slow && retry) {
        sds detail = sdscatprintf(sdsempty(), "Took %lld ms, twice in a row.", elapsed);
        reportFailure("slow", id, b.cmd, detail);
        sdsfree(detail);
    }
    if (ok && context == CTX_OOM && !controlOk(&ex.primary_ctl, "CONFIG SET maxmemory 0")) {
        reportFailure("crash", id, b.cmd, "The server went away after this case.");
        ok = 0;
    }
    /* RESET doesn't undo everything that the CLIENT commands change, and a subscribed client would get
     * keyspace events while the next case is set up. */
    if (globMatch("CLIENT *", b.entry->fullname) || globMatch("*SUBSCRIBE", b.entry->fullname)) disconnect(conn);

done:
    sdsfree(id);
    freeBuild(&b);
    /* The machine may have been busy, so a slow case has to be slow again. */
    if (slow && !retry && !ex.quiet) return runCase(case_index, context, 1);
    if (!ok) ex.server_down = 1;
    return ok;
}

/* ---------------------------------------------------------------------------
 * Digests
 * ------------------------------------------------------------------------- */

/* Append a reply as text, without the values that differ between equal datasets. */
static sds catReply(sds s, const valkeyReply *reply) {
    if (reply->type == VALKEY_REPLY_INTEGER) return sdscatprintf(s, "%lld ", reply->integer);
    if (reply->str) return sdscat(sdscatrepr(s, reply->str, reply->len), " ");
    for (size_t i = 0; i < reply->elements; i++) {
        const char *name = reply->element[i]->str;
        if (name && (!strcmp(name, "seen-time") || !strcmp(name, "active-time") || !strncmp(name, "radix-tree-", 11))) {
            i++;
            continue;
        }
        s = catReply(s, reply->element[i]);
    }
    return sdscat(s, "| ");
}

/* Keys and fields that expire during the comparison are left out. */
static int expiresSoon(long long expire_ms) {
    return expire_ms == -2 || (expire_ms >= 0 && expire_ms < nowMs() + 60000);
}

/* What DEBUG DIGEST leaves out: expire times, and the consumer groups and counters of a stream.
 * Returns NULL if the server went away. */
static sds describeKeys(Conn *conn, const valkeyReply *keys) {
    if (!controlOk(conn, ex.cluster ? "READONLY" : "PING")) return NULL; /* Also reconnects. */
    sds s = sdsempty();
    valkeyReply *reply = NULL, *fields = NULL;
    for (size_t i = 0; i < keys->elements; i++) {
        const valkeyReply *key = keys->element[i];
        valkeyAppendCommand(conn->ctx, "PEXPIRETIME %b", key->str, key->len);
        valkeyAppendCommand(conn->ctx, "TYPE %b", key->str, key->len);
    }
    char *types = zcalloc(keys->elements + 1);
    for (size_t i = 0; i < keys->elements; i++) {
        if (valkeyGetReply(conn->ctx, (void **)&reply) != VALKEY_OK) goto error;
        int soon = expiresSoon(reply->integer);
        if (!soon) {
            s = sdscatrepr(s, keys->element[i]->str, keys->element[i]->len);
            s = sdscatprintf(s, " %lld\n", reply->integer);
        }
        freeReplyObject(reply);
        if (valkeyGetReply(conn->ctx, (void **)&reply) != VALKEY_OK) goto error;
        if (!soon) types[i] = reply->str[0] == 's' && reply->str[2] == 'r' && reply->str[3] == 'e' ? 's' : reply->str[0] == 'h' ? 'h'
                                                                                                                                : 0;
        freeReplyObject(reply);
    }
    for (size_t i = 0; i < keys->elements; i++) {
        const valkeyReply *key = keys->element[i];
        if (types[i] == 's') {
            reply = valkeyCommand(conn->ctx, "XINFO STREAM %b FULL COUNT 0", key->str, key->len);
            if (!reply) goto error;
            s = sdscat(catReply(s, reply), "\n");
            freeReplyObject(reply);
        } else if (types[i] == 'h') {
            fields = valkeyCommand(conn->ctx, "HKEYS %b", key->str, key->len);
            if (!fields) goto error;
            for (size_t j = 0; j < fields->elements; j++) {
                valkeyAppendCommand(conn->ctx, "HPEXPIRETIME %b FIELDS 1 %b", key->str, key->len, fields->element[j]->str, fields->element[j]->len);
            }
            long long sum = 0; /* The order of the fields differs. */
            for (size_t j = 0; j < fields->elements; j++) {
                if (valkeyGetReply(conn->ctx, (void **)&reply) != VALKEY_OK) goto error;
                if (reply->elements == 1 && !expiresSoon(reply->element[0]->integer)) {
                    sum += reply->element[0]->integer / 1000 * (fields->element[j]->len + (unsigned char)fields->element[j]->str[0]);
                }
                freeReplyObject(reply);
            }
            s = sdscatprintf(s, "%lld\n", sum);
            freeReplyObject(fields);
            fields = NULL;
        }
    }
    zfree(types);
    return s;

error:
    if (fields) freeReplyObject(fields);
    zfree(types);
    sdsfree(s);
    disconnect(conn);
    return NULL;
}

/* Compare the dataset with the replica's. Returns 1 if equal, 0 if not and -1 if there's no answer. */
static int compareWithReplica(void) {
    valkeyReply *reply = control(&ex.primary_ctl, "WAIT 1 %d", REPLICA_ACK_MS);
    if (!reply) return -1;
    int acked = reply->type == VALKEY_REPLY_INTEGER && reply->integer >= 1;
    freeReplyObject(reply);
    if (!acked) return -1;
    sds primary = controlString(&ex.primary_ctl, "DEBUG DIGEST");
    sds replica = controlString(&ex.replica_ctl, "DEBUG DIGEST");
    int ret = primary && replica ? !sdscmp(primary, replica) : -1;
    sdsfree(primary);
    sdsfree(replica);
    if (ret != 1) return ret;

    valkeyReply *keys = control(&ex.primary_ctl, "KEYS *");
    if (!keys) return -1;
    primary = describeKeys(&ex.primary_ctl, keys);
    replica = describeKeys(&ex.replica_ctl, keys);
    freeReplyObject(keys);
    ret = primary && replica ? !sdscmp(primary, replica) : -1;
    sdsfree(primary);
    sdsfree(replica);
    return ret;
}

/* The digest leaves out expired hash fields, so a field that expires between two digests changes the
 * result. */
static int setsFieldTtl(void) {
    return globMatch("H*EX*", ex.entry->fullname);
}

static int replicaMatches(void) {
    int ret = compareWithReplica();
    if (ret != 0 || !setsFieldTtl()) return ret;
    usleep(SHORT_TTL_US); /* By now all short TTLs have run out. */
    return compareWithReplica();
}

static int waitForAofRewrite(void) {
    long long start = nowMs();
    while (nowMs() - start < SERVER_TIMEOUT_SEC * 1000) {
        sds info = controlString(&ex.primary_ctl, "INFO persistence");
        if (!info) return 0;
        int busy = strstr(info, "aof_rewrite_in_progress:1") || strstr(info, "aof_rewrite_scheduled:1");
        int ok = strstr(info, "aof_last_bgrewrite_status:ok") != NULL;
        sdsfree(info);
        if (!busy) return ok;
        usleep(10000);
    }
    return 0;
}

/* Rewrite the AOF, load it, and compare the dataset. */
static int aofMatches(void) {
    if (setsFieldTtl()) usleep(SHORT_TTL_US);
    int ret = -1;
    sds before = NULL, after = NULL, before_keys = NULL, after_keys = NULL;
    valkeyReply *keys = control(&ex.primary_ctl, "KEYS *");
    if (!keys || !waitForAofRewrite()) goto done;
    before_keys = describeKeys(&ex.primary_ctl, keys);
    before = controlString(&ex.primary_ctl, "DEBUG DIGEST");
    if (!before_keys || !before) goto done;
    if (!controlOk(&ex.primary_ctl, "BGREWRITEAOF") || !waitForAofRewrite()) goto done;
    if (!controlOk(&ex.primary_ctl, "DEBUG LOADAOF")) goto done;
    after = controlString(&ex.primary_ctl, "DEBUG DIGEST");
    after_keys = describeKeys(&ex.primary_ctl, keys);
    if (after && after_keys) ret = !sdscmp(before, after) && !sdscmp(before_keys, after_keys);

done:
    if (keys) freeReplyObject(keys);
    sdsfree(before);
    sdsfree(after);
    sdsfree(before_keys);
    sdsfree(after_keys);
    return ret;
}

/* Run cases again from an empty dataset, halving the range until one case is left that makes
 * 'matches' fail. */
static int findDigestFailures(const char *oracle, int (*matches)(void), CaseRun *runs, int count) {
    if (!controlOk(&ex.primary_ctl, "FLUSHALL")) {
        ex.server_down = 1;
        return 0;
    }
    for (int i = 0; i < count; i++) {
        if (!runCase(runs[i].case_index, runs[i].context, 0)) return 0;
    }
    if (matches() == 1) return 0;

    if (count > 1) {
        int half = count / 2;
        int found = findDigestFailures(oracle, matches, runs, half);
        found += findDigestFailures(oracle, matches, runs + half, count - half);
        if (found) return found;
    }
    /* A single case, or cases that fail only together. */
    ex.quiet = 0;
    for (int i = 0; i < count; i++) {
        Build b;
        buildCase(&b, &ex.cases[runs[i].case_index], runs[i].case_index, runs[i].context);
        sds id = sdscatprintf(sdsempty(), "%s@%s", b.fc->name, contextNames[runs[i].context]);
        if (i == 0 || i == count - 1) {
            reportFailure(oracle, id, b.cmd, count == 1 ? "The dataset is different." : "The dataset is different after the cases from the first to the last one reported here.");
        }
        sdsfree(id);
        freeBuild(&b);
    }
    ex.quiet = 1;
    return 1;
}

static void checkDigest(const char *oracle, int (*matches)(void), CaseRun *runs, int count) {
    int ret = matches();
    if (ret == 1) return;
    if (ret == -1) {
        sds id = sdscatprintf(sdsempty(), "%s/*", ex.entry->fullname);
        reportFailure(oracle, id, NULL, "The digests could not be compared. A server is down, or the replica did not catch up.");
        sdsfree(id);
        ex.server_down = 1;
        return;
    }
    long long failures = ex.failures;
    ex.quiet = 1;
    findDigestFailures(oracle, matches, runs, count);
    ex.quiet = 0;
    if (ex.failures == failures) {
        sds id = sdscatprintf(sdsempty(), "%s/*", ex.entry->fullname);
        reportFailure(oracle, id, NULL, "The dataset was different once, but not when the cases ran again.");
        sdsfree(id);
    }
}

/* ---------------------------------------------------------------------------
 * The run
 * ------------------------------------------------------------------------- */

/* Set the arity and flags from COMMAND. initFuzzer() doesn't do it for subcommands. */
static void applyCommandInfo(valkeyReply *info, CommandEntry *entries, size_t count) {
    for (size_t i = 0; i < info->elements; i++) {
        valkeyReply *command = info->element[i];
        if (command->type != VALKEY_REPLY_ARRAY || command->elements < 10) continue;
        sds name = sdsnew(command->element[0]->str);
        for (char *p = name; *p; p++) {
            if (*p == '|') *p = ' ';
        }
        for (size_t j = 0; j < count; j++) {
            if (strcasecmp(entries[j].fullname, name)) continue;
            entries[j].arity = command->element[1]->integer;
            entries[j].info.flags = 0;
            for (size_t k = 0; k < command->element[2]->elements; k++) {
                entries[j].info.flags |= mapFlagType(command->element[2]->element[k]->str);
            }
        }
        sdsfree(name);
        applyCommandInfo(command->element[9], entries, count);
    }
}

static int compareEntries(const void *a, const void *b) {
    return strcmp((*(CommandEntry *const *)a)->fullname, (*(CommandEntry *const *)b)->fullname);
}

/* List the selected cases of the current command. */
static CaseRun *selectRuns(int *count, int for_aof) {
    CaseRun *runs = zmalloc(sizeof(CaseRun) * ex.case_count * CTX_COUNT);
    *count = 0;
    for (int context = 0; context < CTX_COUNT; context++) {
        for (int i = 0; i < ex.case_count; i++) {
            /* The AOF only sees the resulting commands, so one context is enough, and 1 MB values
             * would only make the file big. */
            const EdgeValue *value = ex.cases[i].value;
            if (for_aof && (context != CTX_RESP2 || (value && value->len == BIG_STRING))) continue;
            sds id = sdscatprintf(sdsempty(), "%s@%s", ex.cases[i].name, contextNames[context]);
            if (isSelected(id)) {
                Build b;
                buildCase(&b, &ex.cases[i], i, context);
                if (caseAppliesToContext(&b)) {
                    runs[*count].case_index = i;
                    runs[*count].context = context;
                    (*count)++;
                }
                freeBuild(&b);
            }
            sdsfree(id);
        }
    }
    return runs;
}

static void runCommand(const CommandEntry *entry) {
    int count;
    enumerateCases(entry);
    CaseRun *runs = selectRuns(&count, 0);
    if (count) {
        sds rule = sdscatprintf(sdsempty(), "-%s", entry->fullname);
        for (char *p = rule; *p; p++) {
            if (*p == ' ') *p = '|';
        }
        ex.commands_run++;
        if (!controlOk(&ex.primary_ctl, "FLUSHALL") ||
            !controlOk(&ex.primary_ctl, "ACL SETUSER fuzz-nokeys reset on nopass +@all allchannels") ||
            !controlOk(&ex.primary_ctl, "ACL SETUSER fuzz-nocommand reset on nopass +@all allkeys allchannels %s", rule)) {
            reportFailure("crash", entry->fullname, NULL, "The server went away before the first case. The command before it is the likely cause.");
            ex.server_down = 1;
        }
        sdsfree(rule);
        /* One context at a time, since some cases create keys of 256 MB. */
        for (int first = 0, i = 0; i < count && !ex.server_down; i++) {
            runCase(runs[i].case_index, runs[i].context, 0);
            if (ex.server_down || (i + 1 < count && runs[i + 1].context == runs[i].context)) continue;
            if (ex.has_replica) checkDigest("replica-digest", replicaMatches, runs + first, i + 1 - first);
            if (!ex.server_down && !controlOk(&ex.primary_ctl, "FLUSHALL")) ex.server_down = 1;
            first = i + 1;
        }
    }
    zfree(runs);
    freeCases();
}

/* Fill the dataset with the write cases of every command, then check that it survives an AOF rewrite
 * and reload, in both formats of the base file. */
static void runAofCheck(CommandEntry **entries, size_t count) {
    sds appendonly = NULL, preamble = NULL;
    valkeyReply *reply = control(&ex.primary_ctl, "CONFIG GET appendonly");
    if (reply && reply->elements == 2) appendonly = sdsnew(reply->element[1]->str);
    if (reply) freeReplyObject(reply);
    reply = control(&ex.primary_ctl, "CONFIG GET aof-use-rdb-preamble");
    if (reply && reply->elements == 2) preamble = sdsnew(reply->element[1]->str);
    if (reply) freeReplyObject(reply);

    static const char *formats[] = {"yes", "no"};
    for (int f = 0; f < 2 && !ex.server_down; f++) {
        char oracle[32];
        snprintf(oracle, sizeof(oracle), "aof-digest-%s", f == 0 ? "rdb" : "commands");
        if (!controlOk(&ex.primary_ctl, "FLUSHALL") ||
            !controlOk(&ex.primary_ctl, "CONFIG SET aof-use-rdb-preamble %s", formats[f]) ||
            !controlOk(&ex.primary_ctl, "CONFIG SET appendonly yes")) {
            reportFailure(oracle, "setup", NULL, "Could not enable the AOF.");
            break;
        }
        ex.quiet = 1;
        for (size_t i = 0; i < count && !ex.server_down; i++) {
            if (!(entries[i]->info.flags & CMD_WRITE)) continue;
            int run_count;
            enumerateCases(entries[i]);
            CaseRun *runs = selectRuns(&run_count, 1);
            if (run_count) {
                controlOk(&ex.primary_ctl, "FLUSHALL");
                for (int j = 0; j < run_count && !ex.server_down; j++) runCase(runs[j].case_index, runs[j].context, 0);
                ex.quiet = 0;
                if (!ex.server_down) checkDigest(oracle, aofMatches, runs, run_count);
                ex.quiet = 1;
            }
            zfree(runs);
            freeCases();
        }
        ex.quiet = 0;
    }
    if (appendonly) controlOk(&ex.primary_ctl, "CONFIG SET appendonly %s", appendonly);
    if (preamble) controlOk(&ex.primary_ctl, "CONFIG SET aof-use-rdb-preamble %s", preamble);
    sdsfree(appendonly);
    sdsfree(preamble);
}

/* Find the server's role in a deployment, and its first replica if there is one. */
static int inspectServer(void) {
    sds info = controlString(&ex.primary_ctl, "INFO cluster");
    if (!info) return 0;
    ex.cluster = strstr(info, "cluster_enabled:1") != NULL;
    sdsfree(info);
    if (ex.cluster) ex.node_id = controlString(&ex.primary_ctl, "CLUSTER MYID");

    info = controlString(&ex.primary_ctl, "INFO replication");
    if (!info) return 0;
    char *replica = strstr(info, "slave0:ip=");
    if (replica) {
        static char ip[256];
        int port;
        if (sscanf(replica, "slave0:ip=%255[^,],port=%d", ip, &port) == 2) {
            ex.has_replica = 1;
            ex.replica.host = ex.replica_ctl.host = ip;
            ex.replica.port = ex.replica_ctl.port = port;
        }
    }
    sdsfree(info);
    return 1;
}

/* Returns 0 when every oracle passed. */
int runExhaustiveFuzzer(const char *host, int port, cliSSLconfig *ssl_config, const char *log_level, const char *select, sds *skip, int skip_count) {
    long long start = nowMs();
    ex.ssl = ssl_config;
    ex.verbose = !strcmp(log_level, "debug");
    ex.select = select;
    ex.skip = skip;
    ex.skip_count = skip_count;
    ex.primary.host = ex.primary_ctl.host = host;
    ex.primary.port = ex.primary_ctl.port = port;
    if (!ensureConnected(&ex.primary_ctl) || !inspectServer()) {
        fprintf(stderr, "Could not connect to %s:%d\n", host, port);
        return 1;
    }
    /* Expired keys have to stay until a case finds them. */
    if (!controlOk(&ex.primary_ctl, "DEBUG SET-ACTIVE-EXPIRE 0")) {
        fprintf(stderr, "The exhaustive mode needs a server with enable-debug-command.\n");
        return 1;
    }
    if (initFuzzer(ex.primary_ctl.ctx, 0, ex.cluster, FUZZ_MODE_EXHAUSTIVE) == -1) return 1;

    controlOk(&ex.primary_ctl, "SET {t0}dump 10");
    ex.dump_payload = controlString(&ex.primary_ctl, "DUMP {t0}dump");
    sendTemplate(&ex.primary_ctl, "FUNCTION FLUSH", NULL);
    sendTemplate(&ex.primary_ctl, LOAD_LIBRARY, NULL);
    drainSetup(&ex.primary_ctl, 2, "the FUNCTION RESTORE payload");
    ex.function_payload = controlString(&ex.primary_ctl, "FUNCTION DUMP");
    assert(ex.dump_payload && ex.function_payload);

    size_t count;
    CommandEntry *registry = getFuzzerCommands(&count);
    valkeyReply *info = control(&ex.primary_ctl, "COMMAND");
    assert(info && info->type == VALKEY_REPLY_ARRAY);
    applyCommandInfo(info, registry, count);
    freeReplyObject(info);
    CommandEntry **entries = zmalloc(sizeof(CommandEntry *) * count);
    size_t total = count;
    count = 0;
    for (size_t i = 0; i < total; i++) {
        /* A container like CONFIG can't be called on its own. Its subcommands have their own entries. */
        if (!registry[i].has_subcommands || registry[i].arity != -2) entries[count++] = &registry[i];
    }
    qsort(entries, count, sizeof(CommandEntry *), compareEntries);

    for (size_t i = 0; i < count && !ex.server_down; i++) {
        runCommand(entries[i]);
    }
    if (!ex.server_down) runAofCheck(entries, count);
    if (!ex.server_down) {
        controlOk(&ex.primary_ctl, "FLUSHALL");
        controlOk(&ex.primary_ctl, "DEBUG SET-ACTIVE-EXPIRE 1");
        controlOk(&ex.primary_ctl, "ACL DELUSER fuzz-nokeys fuzz-nocommand fuzzuser");
    }

    printf("Exhaustive fuzzer: %d commands, %lld cases, %s replica, %lld failures, %.1f seconds%s\n",
           ex.commands_run, ex.cases_run, ex.has_replica ? "with a" : "without a", ex.failures, (nowMs() - start) / 1000.0,
           ex.server_down ? " (stopped early)" : "");
    if (ex.cases_run == 0) printf("No case matched.\n");

    disconnect(&ex.primary);
    disconnect(&ex.primary_ctl);
    disconnect(&ex.replica);
    disconnect(&ex.replica_ctl);
    sdsfree(ex.dump_payload);
    sdsfree(ex.function_payload);
    sdsfree(ex.node_id);
    zfree(ex.cases);
    zfree(entries);
    cleanupFuzzer();
    return ex.failures > 0 || ex.server_down || ex.cases_run == 0;
}
