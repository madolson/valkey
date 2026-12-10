"""Gate fill for zset-load-first-touch: the zset part of row 76's fill_zr.py, RESP to stdout.
z:<12d> 10000 zsets x 600 members "member:<8d>:<10d>", scores a random permutation of 0..599, filled
round-robin 50 members per zset per round (items spread over the heap). t:<12d> 5000 zsets x 600,
every score 0. The sets (s:) are dropped: they are not zsets and would dilute the loading profile."""
import random
import sys

ZSETS, ZSET_MEMBERS, ZBATCH, TZSETS = 10000, 600, 50, 5000


def resp(*args):
    out = [b"*%d\r\n" % len(args)]
    for a in args:
        a = a.encode()
        out.append(b"$%d\r\n%s\r\n" % (len(a), a))
    return b"".join(out)


def commands():
    rnd = random.Random(1)
    perms = []
    for i in range(ZSETS):
        scores = list(range(ZSET_MEMBERS))
        rnd.shuffle(scores)
        perms.append(scores)
    for j in range(0, ZSET_MEMBERS, ZBATCH):
        for i in range(ZSETS):
            args = []
            for s in perms[i][j:j + ZBATCH]:
                args += [str(s), "member:%08d:%010d" % (s, rnd.randrange(10**10))]
            yield resp("ZADD", "z:%012d" % i, *args)
    for j in range(0, ZSET_MEMBERS, ZBATCH):
        for i in range(TZSETS):
            args = []
            for s in range(j, j + ZBATCH):
                args += ["0", "member:%08d:%010d" % (s, rnd.randrange(10**10))]
            yield resp("ZADD", "t:%012d" % i, *args)


out = sys.stdout.buffer
buf = []
for c in commands():
    buf.append(c)
    if len(buf) >= 1000:
        out.write(b"".join(buf))
        buf = []
out.write(b"".join(buf))
