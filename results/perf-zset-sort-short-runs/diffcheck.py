"""Differential ZUNION/ZINTER/ZUNIONSTORE check: same random inputs to a base and a candidate
server, replies must match exactly. zset-sort-short-runs copy: adds a mode with integer scores
from a small range, so tied runs are 1-20 items (both sides of the insertion sort cutoff). Usage: diffcheck.py BASE_PORT CAND_PORT [ROUNDS]."""
import random
import sys

import redis

bp, cp = int(sys.argv[1]), int(sys.argv[2])
rounds = int(sys.argv[3]) if len(sys.argv) > 3 else 300
servers = [redis.Redis(port=bp), redis.Redis(port=cp)]
for s in servers:
    s.response_callbacks.pop("OBJECT", None)
rnd = random.Random(58)
SCORES = [0, 1, -1, 2.5, -0.0, 1e300, float("inf"), float("-inf"), 3, 7]
checked = 0


def both(*args):
    return [s.execute_command(*args) for s in servers]


for r in range(rounds):
    both("FLUSHALL")
    nkeys = rnd.randint(1, 4)
    for k in range(nkeys):
        n = rnd.choice([0, 1, 5, 129, 300, 1000, rnd.randint(0, 3000)])
        mode = rnd.random()
        dup = mode < 0.33  # few distinct scores, so many score ties
        short = 0.33 <= mode < 0.66  # n / span items per score: short tied runs
        span = max(1, n // rnd.choice([1, 2, 4, 8, 15, 16, 17]))
        universe = rnd.choice([n + 1, 3 * n + 1, 50])
        args = []
        for _ in range(n):
            sc = rnd.choice(SCORES) if dup else rnd.randrange(span) if short else rnd.uniform(-1e6, 1e6)
            args += [repr(sc) if sc == sc else "0", "m%d" % rnd.randrange(universe)]
        if args:
            both("ZADD", "z%d" % k, *args)
    keys = ["z%d" % rnd.randrange(nkeys) for _ in range(rnd.randint(1, 4))]
    opts = []
    if rnd.random() < 0.5:
        opts += ["WEIGHTS"] + [str(rnd.choice([1, 2, -1, 0, 0.5])) for _ in keys]
    if rnd.random() < 0.5:
        opts += ["AGGREGATE", rnd.choice(["SUM", "MIN", "MAX"])]
    for cmd in ("ZUNION", "ZINTER"):
        a, b = both(cmd, len(keys), *keys, *opts, "WITHSCORES")
        assert a == b, (r, cmd, keys, opts)
        checked += 1
    for cmd in ("ZUNIONSTORE", "ZINTERSTORE"):
        a, b = both(cmd, "dst", len(keys), *keys, *opts)
        assert a == b, (r, cmd, keys, opts)
        a, b = both("ZRANGE", "dst", 0, -1, "WITHSCORES")
        assert a == b, (r, cmd, "zrange")
        # rank lookups and later writes on the stored result
        mem = both("ZRANDMEMBER", "dst", 5)[0] or []
        for m in mem:
            a, b = both("ZRANK", "dst", m)
            assert a == b, (r, "zrank", m)
        both("ZADD", "dst", "1.5", "new%d" % r, "2", "m1")
        if mem:
            both("ZREM", "dst", mem[0])
        a, b = both("ZRANGE", "dst", 0, -1, "WITHSCORES")
        assert a == b, (r, cmd, "after writes")
        a, b = both("OBJECT", "ENCODING", "dst")
        assert a == b, (r, "encoding")
        checked += 1
print("diffcheck OK: %d rounds, %d command comparisons" % (rounds, checked))
