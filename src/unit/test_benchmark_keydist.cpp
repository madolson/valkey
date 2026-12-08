/*
 * Copyright (c) Valkey Contributors
 * All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "generated_wrappers.hpp"

#include <cmath>
#include <cstdint>

extern "C" {
#include "valkey-benchmark-keydist.h"
}

static uint64_t test_rand_state = 0;

/* splitmix64, truncated to 62 bits like rand62(). */
static uint64_t testRand62(void) {
    uint64_t z = (test_rand_state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return (z ^ (z >> 31)) & ((1ULL << 62) - 1);
}

#define SAMPLES 1000000
#define KEYS 10000
#define TOP_KEYS (KEYS / 100)

/* Fraction of SAMPLES draws that land in the first TOP_KEYS ranks. */
static double topShare(const keyDist *kd) {
    long long top = 0;
    for (int i = 0; i < SAMPLES; i++) {
        uint64_t k = keyDistSample(kd, testRand62);
        EXPECT_LT(k, (uint64_t)KEYS);
        if (k < TOP_KEYS) top++;
    }
    return (double)top / SAMPLES;
}

static double harmonic(uint64_t n, double s) {
    double h = 0;
    for (uint64_t k = 1; k <= n; k++) h += pow((double)k, -s);
    return h;
}

class BenchmarkKeyDistTest : public ::testing::Test {
  protected:
    void SetUp() override {
        test_rand_state = 12345;
    }
};

TEST_F(BenchmarkKeyDistTest, ZipfTopOnePercentShare) {
    double exponents[] = {0.5, 0.99, 1.0, 1.2, 1.8};
    for (size_t i = 0; i < sizeof(exponents) / sizeof(exponents[0]); i++) {
        double s = exponents[i];
        keyDist kd;
        keyDistInitZipf(&kd, KEYS, s);
        double expected = harmonic(TOP_KEYS, s) / harmonic(KEYS, s);
        EXPECT_NEAR(topShare(&kd), expected, 0.01) << "s=" << s;
    }
}

TEST_F(BenchmarkKeyDistTest, ZipfRankZeroShare) {
    keyDist kd;
    keyDistInitZipf(&kd, KEYS, 0.99);
    long long hits = 0;
    for (int i = 0; i < SAMPLES; i++) {
        if (keyDistSample(&kd, testRand62) == 0) hits++;
    }
    EXPECT_NEAR((double)hits / SAMPLES, 1 / harmonic(KEYS, 0.99), 0.01);
}

TEST_F(BenchmarkKeyDistTest, HotShare) {
    keyDist kd;
    keyDistInitHot(&kd, KEYS, TOP_KEYS, 0.9);
    EXPECT_NEAR(topShare(&kd), 0.9, 0.01);
}

TEST_F(BenchmarkKeyDistTest, UniformTopOnePercentShare) {
    keyDist kd;
    const char *err = NULL;
    ASSERT_EQ(keyDistParse(&kd, "uniform", KEYS, &err), 0);
    EXPECT_NEAR(topShare(&kd), 0.01, 0.001);
}

TEST_F(BenchmarkKeyDistTest, Parse) {
    keyDist kd;
    const char *err = NULL;
    ASSERT_EQ(keyDistParse(&kd, "zipf:0.99", KEYS, &err), 0);
    EXPECT_EQ(kd.type, KEYDIST_ZIPF);
    EXPECT_DOUBLE_EQ(kd.s, 0.99);
    ASSERT_EQ(keyDistParse(&kd, "hot:1:90", KEYS, &err), 0);
    EXPECT_EQ(kd.type, KEYDIST_HOT);
    EXPECT_EQ(kd.hot_keys, 1u);
    EXPECT_DOUBLE_EQ(kd.hot_frac, 0.9);

    const char *bad[] = {"zipf:0", "zipf:2", "zipf:", "zipf:1x", "hot:0:50", "hot:10000:50",
                         "hot:1:101", "hot:1", "hot:-1:5", "hot:1:", "gauss:0.1", ""};
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        err = NULL;
        EXPECT_EQ(keyDistParse(&kd, bad[i], KEYS, &err), -1) << bad[i];
        EXPECT_NE(err, (const char *)NULL) << bad[i];
    }
}
