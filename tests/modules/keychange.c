/* Test module for ValkeyModule_SubscribeToKeyChanges: records every change
 * and returns the log with KEYCHANGE.LOG, which also clears it. A change of a
 * key named held:* holds the writing client's replies until
 * KEYCHANGE.RELEASE. */
#include "valkeymodule.h"

#include <pthread.h>
#include <stdio.h>
#include <string.h>

static ValkeyModuleReplyHold *holds[1024];
static int holds_len = 0;

static ValkeyModuleString *log_entries[1024];
static int log_len = 0;

static void onChange(ValkeyModuleCtx *ctx, const ValkeyModuleKeyChange *ch) {
  if (ch->kind == VALKEYMODULE_KEYCHANGE_KEY && holds_len < 1024 &&
      !strncmp(ValkeyModule_StringPtrLen(ch->key, NULL), "held:", 5)) {
    ValkeyModuleReplyHold *h = ValkeyModule_KeyChangeHoldReply(ctx);
    if (h)
      holds[holds_len++] = h;
  }
  if (log_len == 1024)
    return;
  ValkeyModuleString *s;
  if (ch->kind == VALKEYMODULE_KEYCHANGE_KEY) {
    ValkeyModuleKey *k = ValkeyModule_OpenKey(
        ctx, ch->key, VALKEYMODULE_READ | VALKEYMODULE_OPEN_KEY_NOEFFECTS);
    int exists = ValkeyModule_KeyType(k) != VALKEYMODULE_KEYTYPE_EMPTY;
    ValkeyModule_CloseKey(k);
    if (ch->from_key) {
      s = ValkeyModule_CreateStringPrintf(
          NULL, "key %d %s %s from %d %s", ch->dbid,
          ValkeyModule_StringPtrLen(ch->key, NULL), exists ? "set" : "gone",
          ch->from_dbid, ValkeyModule_StringPtrLen(ch->from_key, NULL));
    } else {
      s = ValkeyModule_CreateStringPrintf(
          NULL, "key %d %s %s", ch->dbid,
          ValkeyModule_StringPtrLen(ch->key, NULL), exists ? "set" : "gone");
    }
  } else if (ch->kind == VALKEYMODULE_KEYCHANGE_FLUSHDB) {
    s = ValkeyModule_CreateStringPrintf(NULL, "flushdb %d", ch->dbid);
  } else {
    s = ValkeyModule_CreateStringPrintf(NULL, "swapdb %d %d", ch->dbid,
                                        ch->dbid2);
  }
  log_entries[log_len++] = s;
}

static int logCommand(ValkeyModuleCtx *ctx, ValkeyModuleString **argv,
                      int argc) {
  VALKEYMODULE_NOT_USED(argv);
  if (argc != 1)
    return ValkeyModule_WrongArity(ctx);
  ValkeyModule_ReplyWithArray(ctx, log_len);
  for (int i = 0; i < log_len; i++) {
    ValkeyModule_ReplyWithString(ctx, log_entries[i]);
    ValkeyModule_FreeString(NULL, log_entries[i]);
  }
  log_len = 0;
  return VALKEYMODULE_OK;
}

/* KEYCHANGE.OWNWRITE key value: a write through this module's own key API,
 * which must not be reported to it. */
static int ownWriteCommand(ValkeyModuleCtx *ctx, ValkeyModuleString **argv,
                           int argc) {
  if (argc != 3)
    return ValkeyModule_WrongArity(ctx);
  ValkeyModuleKey *k = ValkeyModule_OpenKey(ctx, argv[1], VALKEYMODULE_WRITE);
  ValkeyModule_StringSet(k, argv[2]);
  ValkeyModule_CloseKey(k);
  return ValkeyModule_ReplyWithSimpleString(ctx, "OK");
}

static void *releaseThread(void *arg) {
  ValkeyModule_KeyChangeReleaseReply(arg);
  return NULL;
}

/* KEYCHANGE.RELEASE [THREAD]: release every hold, from a thread if asked.
 * Replies with the number released. */
static int releaseCommand(ValkeyModuleCtx *ctx, ValkeyModuleString **argv,
                          int argc) {
  VALKEYMODULE_NOT_USED(argv);
  if (argc > 2)
    return ValkeyModule_WrongArity(ctx);
  int n = holds_len;
  for (int i = 0; i < holds_len; i++) {
    if (argc == 2) {
      pthread_t t;
      pthread_create(&t, NULL, releaseThread, holds[i]);
      pthread_join(t, NULL);
    } else {
      ValkeyModule_KeyChangeReleaseReply(holds[i]);
    }
  }
  holds_len = 0;
  return ValkeyModule_ReplyWithLongLong(ctx, n);
}

int ValkeyModule_OnLoad(ValkeyModuleCtx *ctx, ValkeyModuleString **argv,
                        int argc) {
  VALKEYMODULE_NOT_USED(argv);
  VALKEYMODULE_NOT_USED(argc);
  if (ValkeyModule_Init(ctx, "keychange", 1, VALKEYMODULE_APIVER_1) ==
      VALKEYMODULE_ERR)
    return VALKEYMODULE_ERR;
  if (ValkeyModule_SubscribeToKeyChanges(ctx, onChange) == VALKEYMODULE_ERR)
    return VALKEYMODULE_ERR;
  if (ValkeyModule_CreateCommand(ctx, "keychange.log", logCommand, "", 0, 0,
                                 0) == VALKEYMODULE_ERR)
    return VALKEYMODULE_ERR;
  if (ValkeyModule_CreateCommand(ctx, "keychange.release", releaseCommand, "",
                                 0, 0, 0) == VALKEYMODULE_ERR)
    return VALKEYMODULE_ERR;
  if (ValkeyModule_CreateCommand(ctx, "keychange.ownwrite", ownWriteCommand,
                                 "write", 1, 1, 1) == VALKEYMODULE_ERR)
    return VALKEYMODULE_ERR;
  return VALKEYMODULE_OK;
}
