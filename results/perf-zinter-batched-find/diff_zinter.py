#!/usr/bin/env python3
"""Differential ZINTER/ZINTERSTORE/ZINTERCARD check: base vs cand server, same data.

Usage: diff_zinter.py BASE_PORT CAND_PORT [SEED]
Fills both servers identically with zsets (listpack and BTREE) and sets (intset, listpack,
hashtable) whose sizes cross the 16-member batch boundary, then runs random intersections
with WEIGHTS, AGGREGATE, repeated keys, missing keys and LIMIT, and compares every reply.
"""
import random
import sys

import redis

bp, cp = int(sys.argv[1]), int(sys.argv[2])
rng = random.Random(int(sys.argv[3]) if len(sys.argv) > 3 else 1)
b = redis.Redis(port=bp)
c = redis.Redis(port=cp)
for r in (b, c):
    r.flushall()

SIZES = [0, 1, 15, 16, 17, 31, 32, 33, 100, 129, 200, 600]
keys = []
cmds = []
for n, size in enumerate(SIZES * 2):
    universe = rng.choice([40, 300, 1000])
    members = rng.sample(range(universe), min(size, universe))
    kz = f"z{n}"
    if members:
        scores = []
        for m in members:
            s = rng.choice([rng.randint(-5, 5), rng.random() * 100, float("inf"), float("-inf"), 0])
            scores.append((f"m{m}", s))
        cmds.append(("ZADD", kz, *[x for p in scores for x in (p[1], p[0])]))
    keys.append(kz)
    ks = f"s{n}"
    if members:
        if n % 3 == 0:
            cmds.append(("SADD", ks, *members))  # intset or listpack/hashtable of ints
        else:
            cmds.append(("SADD", ks, *[f"m{m}" for m in members]))
    keys.append(ks)
keys.append("missing")
for cmd in cmds:
    for r in (b, c):
        r.execute_command(*cmd)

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


mism = 0
nonempty = 0
total = 0
for it in range(20000):
    nk = rng.choice([1, 2, 2, 2, 3, 4])
    ks = [rng.choice(keys) for _ in range(nk)]
    if rng.random() < 0.1 and nk > 1:
        ks[1] = ks[0]
    args = []
    if rng.random() < 0.4:
        args += ["WEIGHTS"] + [rng.choice([1, 2, 0, -1, 0.5, "inf", "-inf"]) for _ in ks]
    if rng.random() < 0.4:
        args += ["AGGREGATE", rng.choice(["SUM", "MIN", "MAX"])]
    kind = rng.choice(["inter", "interws", "store", "card"])
    if kind == "inter":
        cmd = ["ZINTER", nk, *ks, *args]
    elif kind == "interws":
        cmd = ["ZINTER", nk, *ks, *args, "WITHSCORES"]
    elif kind == "store":
        cmd = ["ZINTERSTORE", "dst", nk, *ks, *args]
    else:
        cmd = ["ZINTERCARD", nk, *ks]
        if rng.random() < 0.6:
            cmd += ["LIMIT", rng.choice([0, 1, 5, 15, 16, 17, 33])]
    rb, rc = call(b, *cmd), call(c, *cmd)
    if rb[0] == "ok" and rb[1]:
        nonempty += 1
    if kind == "store" and rb[0] == "ok":
        rb = (rb, b.zrange("dst", 0, -1, withscores=True))
        rc = (rc, c.zrange("dst", 0, -1, withscores=True))
    total += 1
    if rb != rc:
        mism += 1
        if mism <= 5:
            print("MISMATCH", cmd, rb, rc)
print(f"commands={total} nonempty={nonempty} mismatches={mism}")
sys.exit(1 if mism else 0)
