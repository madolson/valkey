#!/usr/bin/env python3
"""Differential ZRANGE-family check, base vs cand server.

Usage: diff_zrange.py BASE_PORT CAND_PORT [SEED]
BTREE zsets of 130-3000 members, thinned by ZREM/ZREMRANGEBYRANK so leaves are partly filled,
then random ZRANGE / ZREVRANGE / BYSCORE / BYLEX / LIMIT / WITHSCORES / ZRANGESTORE and ZUNION /
ZINTER over them. Every reply must be identical.
"""
import random
import sys

import redis

bp, cp = int(sys.argv[1]), int(sys.argv[2])
rng = random.Random(int(sys.argv[3]) if len(sys.argv) > 3 else 1)
b, c = redis.Redis(port=bp), redis.Redis(port=cp)
for r in (b, c):
    r.flushall()


def both(*args):
    return b.execute_command(*args), c.execute_command(*args)


keys = []
for n, size in enumerate([130, 200, 500, 1000, 3000] * 2):
    k = "z%d" % n
    args = []
    for i in range(size):
        args += [rng.choice([rng.random(), rng.randint(0, 50), 1.0]), "m%d:%s" % (i, "x" * rng.choice([0, 10, 40]))]
    for i in range(0, len(args), 1000):
        both("ZADD", k, *args[i:i + 1000])
    for _ in range(size // 3):
        both("ZREM", k, "m%d:" % rng.randrange(size), "m%d:%s" % (rng.randrange(size), "x" * 10))
    both("ZREMRANGEBYRANK", k, rng.randrange(50), rng.randrange(50, 120))
    keys.append(k)
print("encodings:", {b.object("encoding", k) for k in keys})

mism = 0
N = 4000
for i in range(N):
    k = rng.choice(keys)
    ln = b.zcard(k)
    s, e = rng.randrange(-ln, ln), rng.randrange(-ln, ln)
    lo, hi = sorted([rng.uniform(-1, 51), rng.uniform(-1, 51)])
    off, cnt = rng.randrange(0, ln), rng.choice([-1, 1, 5, 16, 17, 33, 100, 1000])
    lex = sorted(["[m%d:" % rng.randrange(3000), "(m%d:" % rng.randrange(3000)])
    cmd = rng.choice([
        ["ZRANGE", k, s, e],
        ["ZRANGE", k, s, e, "REV"],
        ["ZREVRANGE", k, s, e, "WITHSCORES"],
        ["ZRANGE", k, 0, -1],
        ["ZRANGE", k, 0, -1, "REV"],
        ["ZRANGEBYSCORE", k, lo, hi, "WITHSCORES", "LIMIT", off, cnt],
        ["ZREVRANGEBYSCORE", k, hi, lo, "LIMIT", off, cnt],
        ["ZRANGEBYSCORE", k, "-inf", "+inf"],
        ["ZRANGEBYLEX", k, lex[0], lex[1], "LIMIT", off, cnt],
        ["ZREVRANGEBYLEX", k, "+", "-", "LIMIT", off, cnt],
        ["ZRANGESTORE", "dst", k, s, e],
        ["ZUNION", 2, k, rng.choice(keys), "WITHSCORES"],
        ["ZINTER", 2, k, rng.choice(keys), "WITHSCORES"],
        ["ZDIFF", 2, k, rng.choice(keys)],
    ])
    rb, rc = both(*cmd)
    if cmd[0] == "ZRANGESTORE":
        rb, rc = (rb, b.zrange("dst", 0, -1, withscores=True)), (rc, c.zrange("dst", 0, -1, withscores=True))
    if rb != rc:
        mism += 1
        if mism <= 5:
            print("MISMATCH", cmd)
print("commands=%d mismatches=%d" % (N, mism))
sys.exit(1 if mism else 0)
