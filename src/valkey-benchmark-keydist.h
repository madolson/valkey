/* Key distributions for valkey-benchmark placeholders.
 *
 * Header only so the unit tests can use it without linking the benchmark.
 * keyDistSample() returns a rank in [0, n): rank 0 is the hottest key. */

#ifndef VALKEY_BENCHMARK_KEYDIST_H
#define VALKEY_BENCHMARK_KEYDIST_H

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef enum keyDistType {
    KEYDIST_UNIFORM = 0,
    KEYDIST_ZIPF,
    KEYDIST_HOT
} keyDistType;

typedef struct keyDist {
    keyDistType type;
    uint64_t n; /* Number of keys. */
    /* zipf: rejection-inversion (Hormann and Derflinger, 1996), O(1) expected
     * per draw with no per-key table. */
    double s;
    double h_integral_x1;
    double h_integral_n;
    double sv;
    /* hot: a fraction of draws goes to the first hot_keys keys. */
    uint64_t hot_keys;
    double hot_frac;
} keyDist;

/* Returns a uniformly distributed 62-bit value. */
typedef uint64_t (*keyDistRandFn)(void);

/* log1p(x)/x, accurate near 0. */
static inline double keyDistHelper1(double x) {
    if (fabs(x) > 1e-8) return log1p(x) / x;
    return 1 - x * (0.5 - x * (1.0 / 3 - 0.25 * x));
}

/* expm1(x)/x, accurate near 0. */
static inline double keyDistHelper2(double x) {
    if (fabs(x) > 1e-8) return expm1(x) / x;
    return 1 + x * 0.5 * (1 + x / 3 * (1 + 0.25 * x));
}

/* Integral of x^-s, shifted so it is continuous at s == 1. */
static inline double keyDistHIntegral(double s, double x) {
    double log_x = log(x);
    return keyDistHelper2((1 - s) * log_x) * log_x;
}

static inline double keyDistH(double s, double x) {
    return exp(-s * log(x));
}

static inline double keyDistHIntegralInverse(double s, double x) {
    double t = x * (1 - s);
    if (t < -1) t = -1;
    return exp(keyDistHelper1(t) * x);
}

static inline void keyDistInitZipf(keyDist *kd, uint64_t n, double s) {
    memset(kd, 0, sizeof(*kd));
    kd->type = KEYDIST_ZIPF;
    kd->n = n;
    kd->s = s;
    kd->h_integral_x1 = keyDistHIntegral(s, 1.5) - 1;
    kd->h_integral_n = keyDistHIntegral(s, (double)n + 0.5);
    kd->sv = 2 - keyDistHIntegralInverse(s, keyDistHIntegral(s, 2.5) - keyDistH(s, 2));
}

static inline void keyDistInitHot(keyDist *kd, uint64_t n, uint64_t hot_keys, double hot_frac) {
    memset(kd, 0, sizeof(*kd));
    kd->type = KEYDIST_HOT;
    kd->n = n;
    kd->hot_keys = hot_keys;
    kd->hot_frac = hot_frac;
}

/* Uniform double in [0, 1). */
static inline double keyDistUnit(keyDistRandFn rnd) {
    return (double)(rnd() >> 9) / (double)(1ULL << 53);
}

static inline uint64_t keyDistSample(const keyDist *kd, keyDistRandFn rnd) {
    switch (kd->type) {
    case KEYDIST_ZIPF:
        for (;;) {
            double u = kd->h_integral_n + keyDistUnit(rnd) * (kd->h_integral_x1 - kd->h_integral_n);
            double x = keyDistHIntegralInverse(kd->s, u);
            uint64_t k = (uint64_t)(x + 0.5);
            if (k < 1) k = 1;
            if (k > kd->n) k = kd->n;
            if ((double)k - x <= kd->sv ||
                u >= keyDistHIntegral(kd->s, (double)k + 0.5) - keyDistH(kd->s, (double)k)) {
                return k - 1;
            }
        }
    case KEYDIST_HOT:
        if (keyDistUnit(rnd) < kd->hot_frac) return rnd() % kd->hot_keys;
        return kd->hot_keys + rnd() % (kd->n - kd->hot_keys);
    default: return rnd() % kd->n;
    }
}

/* Parses "uniform", "zipf:<s>" or "hot:<nkeys>:<pct>" for a keyspace of n
 * keys. Returns 0 on success, or -1 with *err set to a static message. */
static inline int keyDistParse(keyDist *kd, const char *spec, uint64_t n, const char **err) {
    char *end;
    if (!strcmp(spec, "uniform")) {
        memset(kd, 0, sizeof(*kd));
        kd->type = KEYDIST_UNIFORM;
        kd->n = n;
        return 0;
    }
    if (!strncmp(spec, "zipf:", 5)) {
        double s = strtod(spec + 5, &end);
        if (end == spec + 5 || *end != '\0' || !(s > 0 && s < 2)) {
            *err = "zipf exponent must be a number in (0,2)";
            return -1;
        }
        keyDistInitZipf(kd, n, s);
        return 0;
    }
    if (!strncmp(spec, "hot:", 4)) {
        const char *p = spec + 4;
        unsigned long long hot_keys = 0;
        double pct = 0;
        if (*p < '0' || *p > '9') goto hot_err;
        hot_keys = strtoull(p, &end, 10);
        if (end == p || *end != ':') goto hot_err;
        p = end + 1;
        pct = strtod(p, &end);
        if (end == p || *end != '\0' || !(pct >= 0 && pct <= 100)) goto hot_err;
        if (hot_keys == 0 || hot_keys >= n) {
            *err = "hot nkeys must be at least 1 and less than the keyspace length (-r)";
            return -1;
        }
        keyDistInitHot(kd, n, hot_keys, pct / 100);
        return 0;
    hot_err:
        *err = "hot distribution must be hot:<nkeys>:<pct> with pct in [0,100]";
        return -1;
    }
    *err = "unknown key distribution, expected uniform, zipf:<s> or hot:<nkeys>:<pct>";
    return -1;
}

#endif
