"""vph custom prepare step for sunion-mixed-store: the pv-dt sets plus small sets.

Copy of fill_dt.py: sets only (no lists or hashes), plus
  t:<12d>  SMALL small sets x SMALL_MEMBERS members "m:<int>" from the same
           universe (listpack encoding: < set-max-listpack-entries)
The s: sets are generated exactly as in fill_dt.py.

Original description:

Pipes RESP into valkey-cli --pipe. Key names match valkey-benchmark's
__rand_int__ substitution (12-digit zero padded), so workloads with -r N hit
existing keys:
  s:<12d>  SETS sets x SET_MEMBERS members "m:<int>" drawn from [0, SET_UNIVERSE)
           (hashtable encoding: > set-max-listpack-entries)
  l:<12d>  LISTS lists x LIST_LEN elements of ELEM_BYTES bytes
  h:<12d>  HASHES hashes x HASH_FIELDS fields "f:<12d>" of ELEM_BYTES bytes
           (hashtable encoding: > hash-max-listpack-entries, 512 on unstable)
"""
import json
import os
import random
import subprocess
import sys

SETS, SET_MEMBERS, SET_UNIVERSE = 4000, 1000, 20000
SMALL, SMALL_MEMBERS = 4000, 20
LISTS, LIST_LEN = 20000, 200
HASHES, HASH_FIELDS = 10000, 600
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
    rnd = random.Random(2)
    for i in range(SMALL):
        yield resp("SADD", "t:%012d" % i, *["m:%d" % m for m in rnd.sample(range(SET_UNIVERSE), SMALL_MEMBERS)])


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
    out = os.environ.get("VPH_OUT")
    if out:  # vph parses result.json for custom tools; a prepare step is not summarized
        with open(os.path.join(out, "result.json"), "w") as f:
            json.dump({"test": "fill", "ops_per_sec": 0}, f)
    sys.exit(rc)


if __name__ == "__main__":
    main()
