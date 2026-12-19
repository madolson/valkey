/*
 * Copyright (c) Valkey Contributors
 * All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "generated_wrappers.hpp"

extern "C" {
#include "module.h"
#include "server.h"
void createSharedObjects(void);
}
/* The asserts under test only exist in DEBUG_ASSERTIONS builds. */
#ifdef DEBUG_ASSERTIONS
extern hashtableType commandSetType;
extern hashtableType originalCommandSetType;
extern dictType keylistDictType;

/* The debug asserts on declared command keys, each shown firing on a bug that shipped: MSETEX
 * without msetexGetKeys() (#4936) and SORT declaring the wrong STORE destination (#4665). */
class CommandKeysTest : public ::testing::Test {
  protected:
    static void SetUpTestSuite() {
        monotonicInit();
        memset(&server, 0, sizeof(valkeyServer));
        server.hz = CONFIG_DEFAULT_HZ;
        /* Death tests match stderr, so log the assertion there. */
        server.logfile = const_cast<char *>("/dev/stderr");
        createSharedObjects();
        /* Keyspace notifications read the module event listeners. Release the GIL the module system
         * takes, so the next suite can initialize it again. */
        moduleInitModulesSystem();
        moduleReleaseGIL();
        ACLInit();
        server.commands = hashtableCreate(&commandSetType);
        server.orig_commands = hashtableCreate(&originalCommandSetType);
        populateCommandTable();
    }

    void SetUp() override {
        server.dbnum = 1;
        server.db = (serverDb **)zcalloc(sizeof(serverDb *));
        server.db[0] = (serverDb *)zcalloc(sizeof(serverDb));
        server.db[0]->keys = kvstoreCreate(&kvstoreKeysHashtableType, 0, 0);
        server.db[0]->expires = kvstoreCreate(&kvstoreExpiresHashtableType, 0, 0);
        server.db[0]->watched_keys = dictCreate(&keylistDictType);
        c = createClient(NULL);
        c->flag.fake = 1;
    }

    void TearDown() override {
        freeClientArgv(c);
        freeClient(c);
        kvstoreRelease(server.db[0]->keys);
        kvstoreRelease(server.db[0]->expires);
        dictRelease(server.db[0]->watched_keys);
        zfree(server.db[0]);
        zfree(server.db);
        server.db = NULL;
    }

    void setArgv(int argc, const char **argv) {
        freeClientArgv(c);
        c->argv = (robj **)zmalloc(sizeof(robj *) * argc);
        for (int i = 0; i < argc; i++) c->argv[i] = createStringObject(argv[i], strlen(argv[i]));
        c->argc = argc;
        c->argv_len = argc;
    }

    /* Runs the command the way call() does with debug asserts on. */
    void runCommand(struct serverCommand *cmd) {
        c->cmd = c->lastcmd = c->realcmd = cmd;
        debugCommandKeysCheckBegin(c);
        cmd->proc(c);
        debugCommandKeysCheckEnd(c);
    }

    client *c;
};

using CommandKeysDeathTest = CommandKeysTest;

/* What sortGetKeys() returned before #4665 for SORT src STORE by STORE real: the first
 * destination, which the next STORE overrides. */
static int sortGetKeysBefore4665(struct serverCommand *cmd, robj **argv, int argc, getKeysResult *result) {
    UNUSED(cmd);
    UNUSED(argv);
    UNUSED(argc);
    keyReference *keys = getKeysPrepareResult(result, 2);
    keys[0].pos = 1;
    keys[0].flags = CMD_KEY_RO | CMD_KEY_ACCESS;
    keys[1].pos = 3;
    keys[1].flags = CMD_KEY_OW | CMD_KEY_UPDATE;
    result->numkeys = 2;
    return 2;
}

TEST_F(CommandKeysDeathTest, BootCheckFindsMsetexWithoutGetKeysProc) {
    struct serverCommand *msetex = lookupCommandByCString("msetex");
    verifyCommandKeySpecs(server.orig_commands);

    msetex->getkeys_proc = NULL;
    EXPECT_DEATH(verifyCommandKeySpecs(server.orig_commands), "msetex has movable key specs but no getkeys_proc");
    msetex->getkeys_proc = msetexGetKeys;
}

TEST_F(CommandKeysDeathTest, KeyExtractorsAgreeFindsMsetexWithoutGetKeysProc) {
    struct serverCommand msetex = *lookupCommandByCString("msetex");
    const char *argv[] = {"msetex", "2", "a", "1", "b", "2"};
    setArgv(6, argv);
    c->cmd = &msetex;
    debugCommandKeysCheckBegin(c);
    debugCommandKeysCheckEnd(c);

    /* No command body runs here, so the declared keys assert can't fire first. */
    msetex.getkeys_proc = NULL;
    EXPECT_DEATH(
        {
            debugCommandKeysCheckBegin(c);
            debugCommandKeysCheckEnd(c);
        },
        "key_extractors_agree");
}

TEST_F(CommandKeysDeathTest, DeclaredKeysFindsMsetexWithoutGetKeysProc) {
    struct serverCommand msetex = *lookupCommandByCString("msetex");
    const char *argv[] = {"msetex", "2", "a", "1", "b", "2"};
    setArgv(6, argv);

    runCommand(&msetex);
    sds a = sdsnew("a");
    EXPECT_NE(dbFind(server.db[0], a), nullptr);
    sdsfree(a);

    /* This assert fires in the command body, before the key extractor one. */
    msetex.getkeys_proc = NULL;
    setArgv(6, argv);
    EXPECT_DEATH(runCommand(&msetex), "key_declared");
}

TEST_F(CommandKeysDeathTest, DeclaredKeysFindsSortStoreBefore4665) {
    const char *rpush[] = {"rpush", "src", "1"};
    setArgv(3, rpush);
    runCommand(lookupCommandByCString("rpush"));

    struct serverCommand sort = *lookupCommandByCString("sort");
    const char *argv[] = {"sort", "src", "store", "by", "store", "real"};
    setArgv(6, argv);
    runCommand(&sort);
    sds real = sdsnew("real");
    EXPECT_NE(dbFind(server.db[0], real), nullptr);
    sdsfree(real);

    setArgv(6, argv);

    sort.getkeys_proc = sortGetKeysBefore4665;
    EXPECT_DEATH(runCommand(&sort), "key_declared");
}

TEST_F(CommandKeysTest, DeclaredKeysAcceptStackObjectKey) {
    /* RM_CallArgv() runs the command on the module's strings, which can be stack objects. */
    sds name = sdsnew("a");
    robj key;
    initStaticStringObject(key, name);
    robj *argv[] = {createStringObject("get", 3), &key};
    c->argv = argv;
    c->argc = 2;
    runCommand(lookupCommandByCString("get"));
    c->argv = NULL;
    c->argc = 0;
    decrRefCount(argv[0]);
    sdsfree(name);
}
#endif
