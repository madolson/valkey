# Differential SUNION check: same random data on N servers, compare SUNION replies
# (RESP2 list and RESP3 set) against each other and against a client-side union.
# Mixed-store version: numeric members in every encoding so intset/listpack members
# collide with hashtable members; counts queries whose largest set is a hashtable
# and that have a non-hashtable other input (the new fast path).
import random, sys, redis
ports = [int(p) for p in sys.argv[1:]]
rs = [redis.Redis(port=p, decode_responses=True) for p in ports]
import socket
class R3:
    # Minimal RESP3 client: HELLO 3, then commands; parses the types SUNION and HELLO return.
    def __init__(self, port):
        self.s = socket.create_connection(("127.0.0.1", port)); self.f = self.s.makefile("rb"); self.cmd("HELLO", "3")
    def cmd(self, *a):
        out = b"*%d\r\n" % len(a) + b"".join(b"$%d\r\n%s\r\n" % (len(x.encode()), x.encode()) for x in a)
        self.s.sendall(out); return self.read()
    def read(self):
        line = self.f.readline()[:-2]; t, rest = line[:1], line[1:]
        if t in (b"+", b":", b"-"): return rest.decode()
        if t == b"$": d = self.f.read(int(rest) + 2)[:-2]; return d.decode()
        if t == b"%": return [(self.read(), self.read()) for _ in range(int(rest))]
        if t in (b"*", b"~"): return (t.decode(), [self.read() for _ in range(int(rest))])
        raise Exception("unhandled " + repr(line))
r3 = [R3(p) for p in ports]
rng = random.Random(1209)
checks = 0
allht = 0
kinds = {}
mixed = 0
storeht = 0
dstsrc = 0
for it in range(int(__import__("os").environ.get("ITERS", "600"))):
    for r in rs: r.flushall()
    nkeys = rng.randint(1, 8)
    model = {}
    kinds = {}
    for k in range(nkeys):
        kind = rng.choice(["ht", "ht", "htnum", "lp", "lp", "lpnum", "int", "int", "missing"])
        if kind == "missing": continue
        size = {"ht": rng.choice([129, 300, 1000, 3000]), "htnum": rng.choice([600, 1000, 2000]), "lp": rng.randint(1, 100), "lpnum": rng.randint(1, 100), "int": rng.randint(1, 500)}[kind]
        universe = rng.choice([size, size * 2, size * 10])
        if kind in ("int", "htnum"):
            mem = {str(rng.randint(-5, universe)) for _ in range(size)}
            if kind == "htnum": mem |= {"m%d" % rng.randint(0, universe) for _ in range(size // 2)}
        elif kind == "lpnum":
            mem = {rng.choice(["m%d", "%d"]) % rng.randint(0, universe) for _ in range(size)}
        else:
            mem = {"m%d" % rng.randint(0, universe) for _ in range(size)}
            if kind == "ht": mem |= {str(rng.randint(0, universe)) for _ in range(size // 4)}
            if kind == "ht": mem |= {"x" * 70 + str(i) for i in range(3)}  # long members
        model["k%d" % k] = mem
        kinds["k%d" % k] = kind
        for r in rs:
            p = r.pipeline(transaction=False)
            ml = list(mem)
            for i in range(0, len(ml), 500): p.sadd("k%d" % k, *ml[i:i+500])
            p.execute()
        kinds["k%d" % k] = rs[0].object("encoding", "k%d" % k)
    for q in range(6):
        if q == 5:
            # SUNIONSTORE into one of its own sources (last query: it changes the data).
            args = [rng.choice(["k%d" % i for i in range(nkeys)] + ["nokey"]) for _ in range(rng.randint(1, 4))]
            expect = sorted(set().union(*[model.get(a, set()) for a in args]))
            encs = []
            for i, r in enumerate(rs):
                n = r.sunionstore(args[0], *args)
                if n != len(expect) or sorted(r.smembers(args[0])) != expect: print("MISMATCH dst-is-source", ports[i], args); sys.exit(1)
                encs.append(r.object("encoding", args[0]) if expect else None)
            if len(set(encs)) > 1: print("ENCODING dst-is-source", args, encs); sys.exit(1)
            dstsrc += 1
            checks += 1
            break
        args = [rng.choice(["k%d" % i for i in range(nkeys)] + ["nokey"]) for _ in range(rng.randint(1, 6))]
        present = [a for a in args if a in model]
        if present:
            big = present[0]
            for a in present:
                if len(model[a]) > len(model[big]): big = a
            mixed += kinds[big] == "hashtable" and any(kinds[a] != "hashtable" for a in set(present))
        allht += bool(present) and all(kinds[a] == "hashtable" for a in present) and len(set(present)) > 1
        expect = sorted(set().union(*[model.get(a, set()) for a in args]))
        encs = []
        for i, r in enumerate(rs):
            got = r.sunion(*args)
            gl = sorted(got) if isinstance(got, (list, set)) else got
            if gl != expect: print("MISMATCH resp2 port", ports[i], args, len(gl), len(expect)); sys.exit(1)
            raw = r.execute_command("SUNION", *args)
            if len(raw) != len(expect): print("DUP resp2", ports[i], args); sys.exit(1)
            t3, g3 = r3[i].cmd("SUNION", *args)
            if t3 != "~" or sorted(g3) != expect: print("MISMATCH resp3", ports[i], args); sys.exit(1)
            r.sunionstore("dst", *args)
            if sorted(r.smembers("dst")) != expect: print("MISMATCH store", ports[i], args); sys.exit(1)
            encs.append(r.object("encoding", "dst") if expect else None)
            r.delete("dst")
            checks += 1
        if len(set(encs)) > 1: print("ENCODING store", args, encs); sys.exit(1)
        storeht += encs[0] == "hashtable" and kinds.get(big) == "hashtable" if present else 0
print("store hashtable results with hashtable largest input:", storeht, "; dst-is-source stores:", dstsrc)
print("OK", checks, "checks;", mixed, "queries largest-hashtable with a non-hashtable input;", allht, "queries all-hashtable with >1 distinct set;", "checks across", ports)
