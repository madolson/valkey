/*
 * Copyright (c) Valkey Contributors
 * All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "generated_wrappers.hpp"

extern "C" {
#include "ziplist.h"
}

/* An integer entry has a null sval. */
typedef struct {
    const char *sval;
    unsigned int slen;
    long long lval;
} expectedEntry;

typedef struct {
    const expectedEntry *expected;
    unsigned int len;
    unsigned int index;
} iterationState;

/* Reads each entry from the ziplistValidateIntegrity callback, the same way rdb.c does. */
static int compareEntry(unsigned char *p, unsigned int head_count, void *userdata) {
    iterationState *state = (iterationState *)userdata;
    unsigned char *sval;
    unsigned int slen = 0;
    long long lval = 0;

    EXPECT_EQ(head_count, state->len);
    if (state->index >= state->len) return 0;
    const expectedEntry *e = &state->expected[state->index++];

    if (!ziplistGet(p, &sval, &slen, &lval)) return 0;
    if (e->sval == nullptr) return sval == nullptr && lval == e->lval;
    return sval != nullptr && slen == e->slen && memcmp(sval, e->sval, slen) == 0;
}

static void verifyEntries(char *zl, size_t size, const expectedEntry *expected, unsigned int len) {
    iterationState state = {expected, len, 0};
    ASSERT_TRUE(ziplistValidateIntegrity((unsigned char *)zl, size, 1, compareEntry, &state));
    ASSERT_EQ(state.index, len);
}

class ZiplistTest : public ::testing::Test {
};

TEST_F(ZiplistTest, ziplistCreateIntList) {
    alignas(uint32_t) char zl[] = "\x4b\x00\x00\x00"
                                  "\x2c\x00\x00\x00"
                                  "\x06\x00"
                                  "\x00\xe0\x00\x00\x00\x00\x01\x00\x00\x00"
                                  "\x0a\xfe\x9c"
                                  "\x03\xfe\x64"
                                  "\x03\xf0\x00\xf4\x01"
                                  "\x05\x0b"
                                  "non integer"
                                  "\x0d\x1c"
                                  "much much longer non integer"
                                  "\xff";
    expectedEntry expected[] = {
        {nullptr, 0, 4294967296},
        {nullptr, 0, -100},
        {nullptr, 0, 100},
        {nullptr, 0, 128000},
        {"non integer", 11, 0},
        {"much much longer non integer", 28, 0},
    };
    verifyEntries(zl, sizeof(zl) - 1, expected, 6);
}

TEST_F(ZiplistTest, ziplistHeaderRawByteLayout) {
    /* The header fields are little-endian on every architecture. */
    alignas(uint32_t) char zl[] = "\x11\x00\x00\x00"
                                  "\x0a\x00\x00\x00"
                                  "\x01\x00"
                                  "\x00\x04"
                                  "test"
                                  "\xff";
    expectedEntry expected[] = {{"test", 4, 0}};
    verifyEntries(zl, sizeof(zl) - 1, expected, 1);
}

TEST_F(ZiplistTest, ziplistIterateThroughFullList) {
    alignas(uint32_t) char zl[] = "\x21\x00\x00\x00"
                                  "\x1c\x00\x00\x00"
                                  "\x04\x00"
                                  "\x00\x05"
                                  "hello"
                                  "\x07\x03"
                                  "foo"
                                  "\x05\x04"
                                  "quux"
                                  "\x06\xc0\x00\x04"
                                  "\xff";
    expectedEntry expected[] = {
        {"hello", 5, 0},
        {"foo", 3, 0},
        {"quux", 4, 0},
        {nullptr, 0, 1024},
    };
    verifyEntries(zl, sizeof(zl) - 1, expected, 4);
}

TEST_F(ZiplistTest, ziplistRegressionTestForOver255ByteStrings) {
    alignas(uint32_t) char zl[] = "\x15\x02\x00\x00"
                                  "\x0d\x01\x00\x00"
                                  "\x02\x00"
                                  "\x00\x41\x00"
                                  "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
                                  "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
                                  "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
                                  "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
                                  "\xfe\x03\x01\x00\x00\x41\x00"
                                  "yyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyy"
                                  "yyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyy"
                                  "yyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyy"
                                  "yyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyy"
                                  "\xff";
    char v1[256], v2[256];
    memset(v1, 'x', sizeof(v1));
    memset(v2, 'y', sizeof(v2));
    expectedEntry expected[] = {{v1, 256, 0}, {v2, 256, 0}};
    verifyEntries(zl, sizeof(zl) - 1, expected, 2);
}
