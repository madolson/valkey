/*
 * Copyright (c) Valkey Contributors
 * All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Unit tests for valkey-benchmark-schedule.h (valkey-benchmark --open-loop).
 */

#include "generated_wrappers.hpp"

extern "C" {
#include "valkey-benchmark-schedule.h"
}

class BenchmarkScheduleTest : public ::testing::Test {};

/* 4 clients sharing 1000 rps: each client sends every 4 ms and client k is
 * offset by k ms, so the aggregate is one request every 1 ms. */
TEST_F(BenchmarkScheduleTest, ClientsAreStaggered) {
    long long start = 5000000;
    ASSERT_EQ(openLoopIntendedUs(start, 0, 0, 4, 1000), start);
    ASSERT_EQ(openLoopIntendedUs(start, 0, 1, 4, 1000), start + 1000);
    ASSERT_EQ(openLoopIntendedUs(start, 0, 3, 4, 1000), start + 3000);
    ASSERT_EQ(openLoopIntendedUs(start, 1, 0, 4, 1000), start + 4000);
    ASSERT_EQ(openLoopIntendedUs(start, 2, 1, 4, 1000), start + 9000);
}

/* The schedule is computed from the start, so an interval that is not a whole
 * number of microseconds does not drift. */
TEST_F(BenchmarkScheduleTest, NoDrift) {
    /* 3 rps from one client: 333333.33 us interval. */
    ASSERT_EQ(openLoopIntendedUs(0, 1, 0, 1, 3), 333333);
    ASSERT_EQ(openLoopIntendedUs(0, 2, 0, 1, 3), 666666);
    ASSERT_EQ(openLoopIntendedUs(0, 3, 0, 1, 3), 1000000);
    ASSERT_EQ(openLoopIntendedUs(0, 3000000, 0, 1, 3), 1000000000000LL);
    /* 50 clients at 50000 rps for 1 hour does not overflow. */
    long long seq = 3600LL * 1000;
    ASSERT_EQ(openLoopIntendedUs(0, seq, 49, 50, 50000), 3600LL * 1000000 + 980);
}

TEST_F(BenchmarkScheduleTest, DelayRoundsDown) {
    ASSERT_EQ(openLoopDelayMs(10000, 10000), 0);
    ASSERT_EQ(openLoopDelayMs(10000, 9001), 0);
    ASSERT_EQ(openLoopDelayMs(10000, 9000), 1);
    ASSERT_EQ(openLoopDelayMs(10000, 7500), 2);
    /* Behind schedule: send now, keep the backlog. */
    ASSERT_EQ(openLoopDelayMs(10000, 500000), 0);
}

TEST_F(BenchmarkScheduleTest, ResponseStart) {
    /* Late: measured from the intended time. */
    ASSERT_EQ(openLoopResponseStart(1000, 501000), 1000);
    ASSERT_EQ(openLoopResponseStart(1000, 1000 + OPEN_LOOP_LATE_US + 1), 1000);
    /* Within the timer granularity, early or late: measured from the send. */
    ASSERT_EQ(openLoopResponseStart(1000, 1000 + OPEN_LOOP_LATE_US), 1000 + OPEN_LOOP_LATE_US);
    ASSERT_EQ(openLoopResponseStart(1000, 1000), 1000);
    ASSERT_EQ(openLoopResponseStart(1000, 400), 400);
}
