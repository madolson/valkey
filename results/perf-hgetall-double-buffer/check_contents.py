#!/usr/bin/env python3
"""HGETALL/HKEYS/HVALS against inserted contents, hashtable-encoded hashes, sizes around batch edges."""
import socket, sys, random
port = int(sys.argv[1])
s = socket.create_connection(("127.0.0.1", port)); f = s.makefile("rb")
def cmd(*a):
    out = b"*%d\r\n" % len(a) + b"".join(b"$%d\r\n%s\r\n" % (len(x), x) for x in (y if isinstance(y, bytes) else str(y).encode() for y in a))
    s.sendall(out); return read()
def read():
    l = f.readline(); t, r = l[:1], l[1:-2]
    if t == b"*": return [read() for _ in range(int(r))]
    if t == b"$":
        n = int(r); return None if n < 0 else f.read(n + 2)[:-2]
    if t == b"-": raise RuntimeError(r)
    return r
cmd("CONFIG", "SET", "hash-max-listpack-entries", "0")
bad = 0
for n in list(range(1, 70)) + [100, 600, 1000]:
    for vl in (1, 40, 64, 120):
        cmd("DEL", "h"); d = {}
        for i in range(n):
            k = b"f%d" % i; v = bytes(random.choice(b"abcdef") for _ in range(vl)); d[k] = v; cmd("HSET", "h", k, v)
        assert cmd("OBJECT", "ENCODING", "h") == b"hashtable"
        ga = cmd("HGETALL", "h"); got = dict(zip(ga[::2], ga[1::2]))
        ok = got == d and len(ga) == 2 * n and sorted(cmd("HKEYS", "h")) == sorted(d) and sorted(cmd("HVALS", "h")) == sorted(d.values())
        if not ok: bad += 1; print("MISMATCH", n, vl)
print("cases bad:", bad)
