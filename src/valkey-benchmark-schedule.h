/*
 * Copyright (c) Valkey Contributors
 * All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Open-loop request schedule for valkey-benchmark --open-loop.
 *
 * Every client sends on a fixed schedule instead of right after the previous
 * reply. Latency measured from the intended send time includes the time a
 * request spent waiting behind a stalled server, which a closed loop hides
 * (coordinated omission).
 */

#ifndef VALKEY_BENCHMARK_SCHEDULE_H
#define VALKEY_BENCHMARK_SCHEDULE_H

/* Intended send time in microseconds of request 'seq' of client 'id', when
 * 'clients' clients share 'rps' requests per second starting at 'start'.
 * Client k is offset by k slots so the aggregate arrivals are evenly spaced.
 * The time is computed from the start, not the previous request, so rounding
 * never accumulates and a client that falls behind keeps its backlog. */
static inline long long openLoopIntendedUs(long long start, long long seq, int id, int clients, int rps) {
    return start + ((seq * clients + id) * 1000000LL) / rps;
}

/* Milliseconds to wait at 'now' before sending a request intended at
 * 'intended', both in microseconds. 0 means send now. Event loop timers have
 * millisecond granularity and fire up to 1 ms late, so this rounds down. */
static inline long long openLoopDelayMs(long long intended, long long now) {
    return intended > now ? (intended - now) / 1000 : 0;
}

/* A request sent more than this many microseconds after its intended time is
 * late. This is the event loop's timer granularity. */
#define OPEN_LOOP_LATE_US 1000

/* Start time for response latency. A late request is measured from its
 * intended send time, so time spent waiting behind a stalled server counts.
 * A request sent within the timer granularity of its intended time is measured
 * from the actual send, so on-time requests match service latency. */
static inline long long openLoopResponseStart(long long intended, long long sent) {
    return sent - intended > OPEN_LOOP_LATE_US ? intended : sent;
}

#endif
