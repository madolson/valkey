#!/usr/bin/env python3
"""Differential ZINTER/ZUNION/ZDIFF (+STORE, WITHSCORES) check, base vs cand server.

Usage: diff_noalloc.py BASE_PORT CAND_PORT [SEED]
Member lengths cross the 64 B lookup-buffer boundary (sds5/sds8 headers: 31/32 and 59-62 B,
up to 300 B), integer members (intset and listpack ints), listpack and BTREE zsets, intset,
listpack and hashtable sets, repeated and missing keys, WEIGHTS and AGGREGATE.
"""
import random
import sys

import redis

bp, cp = int(sys.argv[1]), int(sys.argv[2])
rng = random.Random(int(sys.argv[3]) if len(sys.argv) > 3 else 1)
b, c = redis.Redis(port=bp), redis.Redis(port=cp)
for r in (b, c):
    r.flushall()

LENS = [0, 1, 5, 30, 31, 32, 33, 58, 59, 60, 61, 62, 63, 100, 300]


def member(i):
    kind = rng.random()
    if kind < 0.25:
        return str(i)  # integer member
    n = rng.choice(LENS)
    base = "m%d:" % i
    return base + "x" * max(0, n - len(base))


universe = [member(i) for i in range(400)]
keys = []
for n, size in enumerate([0, 1, 10, 100, 128, 129, 300, 400] * 3):
    mem = rng.sample(universe, size)
    kz = "z%d" % n
    if mem:
        args = []
        for m in mem:
            args += [rng.choice([0, 1, -2, 2.5, 1e300, "inf", "-inf", rng.random()]), m]
        for r in (b, c):
            r.execute_command("ZADD", kz, *args)
    keys.append(kz)
    ks = "s%d" % n
    smem = [m for m in mem if m.isdigit()] if n % 3 == 0 else mem
    if smem:
        for r in (b, c):
            r.execute_command("SADD", ks, *smem)
    keys.append(ks)
keys.append("missing")
enc = {}
for k in keys:
    e = b.object("encoding", k)
    enc[e] = enc.get(e, 0) + 1
print("encodings:", enc)


def call(r, *a):
    try:
        return ("ok", r.execute_command(*a))
    except redis.ResponseError as e:
        return ("err", str(e))


mism = total = nonempty = 0
for it in range(20000):
    nk = rng.choice([1, 2, 2, 2, 3, 4])
    ks = [rng.choice(keys) for _ in range(nk)]
    if rng.random() < 0.1 and nk > 1:
        ks[1] = ks[0]
    op = rng.choice(["ZINTER", "ZUNION", "ZDIFF"])
    args = []
    if op != "ZDIFF":
        if rng.random() < 0.4:
            args += ["WEIGHTS"] + [rng.choice([1, 2, 0, -1, 0.5, "inf", "-inf"]) for _ in ks]
        if rng.random() < 0.4:
            args += ["AGGREGATE", rng.choice(["SUM", "MIN", "MAX"])]
    store = rng.random() < 0.4
    if store:
        cmd = [op + "STORE", "dst", nk, *ks, *args]
    else:
        cmd = [op, nk, *ks, *args] + (["WITHSCORES"] if rng.random() < 0.5 else [])
    rb, rc = call(b, *cmd), call(c, *cmd)
    if rb[0] == "ok" and rb[1]:
        nonempty += 1
    if store and rb[0] == "ok":
        rb = (rb, b.zrange("dst", 0, -1, withscores=True), b.object("encoding", "dst"))
        rc = (rc, c.zrange("dst", 0, -1, withscores=True), c.object("encoding", "dst"))
    total += 1
    if rb != rc:
        mism += 1
        if mism <= 5:
            print("MISMATCH", cmd, rb, rc)
print("commands=%d nonempty=%d mismatches=%d" % (total, nonempty, mism))
sys.exit(1 if mism else 0)
