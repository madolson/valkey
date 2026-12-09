"""vph custom prepare step, copied from perf-findbatch-prefetch for setop-reply-sync-free.

Change from the original: the H: hashes are not created (no workload here reads them; saves
fill time per round). The random draws for Z: are unchanged because the hash loop still
consumes its rnd.sample calls.


valkey-benchmark replaces every __rand_int__ with a 12-digit zero-padded number
in [0, -r), one range for all placeholders. With -r UNIVERSE each key below
exists and each queried member/field is present with probability
MEMBERS / UNIVERSE = 1/2:
  S:<12d>  KEYS sets of MEMBERS members "m:<12d>" (hashtable encoding)
  H:<12d>  KEYS hashes of MEMBERS fields "f:<12d>", ELEM_BYTES-byte values
  Z:<12d>  KEYS zsets of MEMBERS members "m:<12d>" (skiplist encoding)
Lists for the lpush control are created by the workload itself.
"""
import json
import os
import random
import subprocess
import sys

KEYS, UNIVERSE, MEMBERS = 3000, 3000, 1500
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
    for i in range(KEYS):
        members = ["m:%012d" % m for m in rnd.sample(range(UNIVERSE), MEMBERS)]
        for j in range(0, MEMBERS, BATCH):
            yield resp("SADD", "S:%012d" % i, *members[j:j + BATCH])
    for i in range(KEYS):
        fields = ["f:%012d" % m for m in rnd.sample(range(UNIVERSE), MEMBERS)]
        for j in range(0, MEMBERS, BATCH):
            args = []
            for f in fields[j:j + BATCH]:
                args += [f, val]
            if False:
                yield resp("HSET", "H:%012d" % i, *args)
    for i in range(KEYS):
        members = ["m:%012d" % m for m in rnd.sample(range(UNIVERSE), MEMBERS)]
        for j in range(0, MEMBERS, BATCH):
            args = []
            for k, m in enumerate(members[j:j + BATCH]):
                args += [str(j + k), m]
            yield resp("ZADD", "Z:%012d" % i, *args)


def main():
    tools = json.loads(os.environ["VPH_TOOLS"])
    cli = os.path.join(os.path.dirname(tools["valkey-benchmark"]), "valkey-cli")
    pwf = os.environ.get("VPH_PASSWORD_FILE", "")
    pw = open(pwf).read().strip() if pwf and os.path.exists(pwf) else ""
    env = dict(os.environ)
    if pw:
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
    def q(*a):
        return subprocess.run(base + list(a), env=env, capture_output=True, text=True).stdout.strip()
    print(q("INFO", "keyspace"))
    print([l for l in q("INFO", "memory").splitlines() if l.startswith("used_memory_human")])
    print("encodings", q("OBJECT", "ENCODING", "S:%012d" % 0), q("OBJECT", "ENCODING", "H:%012d" % 0),
          q("OBJECT", "ENCODING", "Z:%012d" % 0))
    out = os.environ.get("VPH_OUT")
    if out:
        with open(os.path.join(out, "result.json"), "w") as f:
            json.dump({"test": "fill", "ops_per_sec": 0}, f)
    sys.exit(rc)


if __name__ == "__main__":
    main()
