"""vph custom prepare step for zsetop-btree-prefetch, copied unchanged from results/perf-zrange-fbtree-prefetch/fill_zr.py (itself from docs/specs/fill_dt.py).

Changes from the original: no lists or hashes; adds zsets. Key names match valkey-benchmark's
__rand_int__ substitution (12-digit zero padded):
  s:<12d>  SETS sets x SET_MEMBERS members (hashtable), unchanged, for the smembers control
  z:<12d>  ZSETS zsets x ZSET_MEMBERS members "member:<8d>:<10d>" (26 B), scores a random
           permutation of 0..ZSET_MEMBERS-1 (BTREE: > zset-max-listpack-entries 128).
           Filled round-robin, ZBATCH members per zset per round, in random score order, so a
           zset's items are spread over the heap and not allocated in rank order.
  t:<12d>  TZSETS zsets x ZSET_MEMBERS members, same member format, every score 0 (all ties),
           added for zset-load-order-check-score (the sdscmp path of the RDB load order check).
"""
import json
import os
import random
import subprocess
import sys

SETS, SET_MEMBERS, SET_UNIVERSE = 4000, 1000, 20000
ZSETS, ZSET_MEMBERS, ZBATCH = 10000, 600, 50
TZSETS = 5000
ELEM_BYTES = 64
BATCH = 100


def resp(*args):
    out = [b"*%d\r\n" % len(args)]
    for a in args:
        if isinstance(a, str):
            a = a.encode()
        out.append(b"$%d\r\n%s\r\n" % (len(a), a))
    return b"".join(out)


def commands():
    rnd = random.Random(1)
    val = b"v" * ELEM_BYTES
    for i in range(SETS):
        key = "s:%012d" % i
        members = rnd.sample(range(SET_UNIVERSE), SET_MEMBERS)
        for j in range(0, SET_MEMBERS, BATCH):
            yield resp("SADD", key, *["m:%d" % m for m in members[j:j + BATCH]])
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


def main():
    tools = json.loads(os.environ["VPH_TOOLS"])
    cli = os.path.join(os.path.dirname(tools["valkey-benchmark"]), "valkey-cli")
    pwf = os.environ.get("VPH_PASSWORD_FILE", "")
    pw = open(pwf).read().strip() if pwf and os.path.exists(pwf) else ""
    env = dict(os.environ)
    if pw:  # vph dropped auth on 2026-12-09; older runs still have a password
        env["VALKEYCLI_AUTH"] = pw
    base = [cli, "-h", os.environ["VPH_HOST"], "-p", os.environ["VPH_PORT"]]
    p = subprocess.Popen(base + ["--pipe"], stdin=subprocess.PIPE, env=env)
    buf = []
    for c in commands():
        buf.append(c)
        if len(buf) >= 1000:
            p.stdin.write(b"".join(buf))
            buf = []
    p.stdin.write(b"".join(buf))
    p.stdin.close()
    rc = p.wait()
    info = subprocess.run(base + ["INFO", "keyspace"], env=env, capture_output=True, text=True).stdout
    mem = subprocess.run(base + ["INFO", "memory"], env=env, capture_output=True, text=True).stdout
    print(info.strip())
    print([l for l in mem.splitlines() if l.startswith("used_memory_human")])
    enc = subprocess.run(base + ["OBJECT", "ENCODING", "z:%012d" % 0], env=env, capture_output=True, text=True).stdout
    card = subprocess.run(base + ["ZCARD", "z:%012d" % (ZSETS - 1)], env=env, capture_output=True, text=True).stdout
    print("zset encoding", enc.strip(), "zcard", card.strip())
    enc = subprocess.run(base + ["OBJECT", "ENCODING", "t:%012d" % 0], env=env, capture_output=True, text=True).stdout
    card = subprocess.run(base + ["ZCARD", "t:%012d" % (TZSETS - 1)], env=env, capture_output=True, text=True).stdout
    print("ties zset encoding", enc.strip(), "zcard", card.strip())
    out = os.environ.get("VPH_OUT")
    if out:  # vph parses result.json for custom tools; a prepare step is not summarized
        with open(os.path.join(out, "result.json"), "w") as f:
            json.dump({"test": "fill", "ops_per_sec": 0}, f)
    sys.exit(rc)


if __name__ == "__main__":
    main()
