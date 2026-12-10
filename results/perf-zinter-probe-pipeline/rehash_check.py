#!/usr/bin/env python3
"""ZINTER/ZINTERCARD while the second input's hashtable is rehashing, and with it repeated.
Usage: rehash_check.py BASE_PORT CAND_PORT. Inside one MULTI: grow zset b past a resize with one
member per ZADD (so its table can be mid-rehash), then intersect. Compares base vs cand replies; prints how many
transactions saw b rehashing (DEBUG HTSTATS-KEY)."""
import random, sys
import redis
bp, cp = int(sys.argv[1]), int(sys.argv[2])
rng = random.Random(7)
servers = [redis.Redis(port=p) for p in (bp, cp)]
for r in servers:
    r.flushall()
mism = rehashing = 0
for t in range(300):
    na = rng.choice([129, 200, 600]); nb = rng.choice([130, 257, 513, 1025, 2049])
    univ = rng.choice([300, 1000, 5000])
    a = {f"m{rng.randrange(univ)}": rng.random() for _ in range(na)}
    b = {f"m{rng.randrange(univ)}": rng.random() for _ in range(nb)}
    lim = rng.choice([1, 5, 17, 40])
    out = []
    for r in servers:
        r.delete("a", "b")
        r.zadd("a", a)
        items = list(b.items())
        r.zadd("b", dict(items[:130]))
        p = r.pipeline(transaction=True)
        for k, v in items[130:]:  # one member per ZADD: each insert may start or step a rehash
            p.zadd("b", {k: v})
        p.execute_command("DEBUG", "HTSTATS-KEY", "b")
        p.execute_command("ZINTER", 2, "a", "b", "WITHSCORES")
        p.execute_command("ZINTER", 3, "a", "b", "b", "WITHSCORES")
        p.execute_command("ZINTERCARD", 2, "a", "b", "LIMIT", lim)
        p.execute_command("ZINTERSTORE", "d", 3, "b", "a", "b", "AGGREGATE", "MAX")
        p.zrange("d", 0, -1, withscores=True)
        res = p.execute(raise_on_error=False)
        if r is servers[1] and isinstance(res[-6], bytes) and b"Hash table 1" in res[-6]:
            rehashing += 1
        out.append(res[-5:])
    if out[0] != out[1]:
        mism += 1
print(f"transactions=300 rehashing_seen={rehashing} mismatches={mism}")
