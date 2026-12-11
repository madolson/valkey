"""vph custom step for bacd-fill (row 93). Not a measurement: reports ops_per_sec 1.0 so verdict.py
and paired.py see a constant, NEUTRAL row. Usage: memstep.py snap|reload
  snap    print INFO memory and MEMORY MALLOC-STATS.
  reload  layout-neutral reload through the RDB load path: DUMP every key (s:0..3999, z:0..9999, in
          that order), FLUSHALL SYNC, RESTORE every key in the same order, then the same captures.
          RESTORE calls rdbLoadObject (src/cluster.c:275), which presizes each zset's table once
          (src/rdb.c:2328). Stands in for DEBUG RELOAD: vph reserves enable-debug-command.
Output goes to stdout (vph keeps it as raw.txt).
"""
import json
import os
import socket
import subprocess
import sys
import time

SETS, ZSETS, BATCH = 4000, 10000, 200


class Conn:
    def __init__(self, host, port):
        self.s = socket.create_connection((host, port))
        self.f = self.s.makefile("rb", buffering=1 << 20)

    def send(self, cmds):
        out = []
        for args in cmds:
            out.append(b"*%d\r\n" % len(args))
            for a in args:
                a = a if isinstance(a, bytes) else str(a).encode()
                out.append(b"$%d\r\n%s\r\n" % (len(a), a))
        self.s.sendall(b"".join(out))

    def reply(self):
        line = self.f.readline()
        t, rest = line[:1], line[1:-2]
        if t in (b"+", b":"):
            return rest
        if t == b"-":
            raise RuntimeError(rest.decode())
        if t == b"$":
            n = int(rest)
            if n < 0:
                return None
            data = self.f.read(n + 2)
            return data[:-2]
        raise RuntimeError("unexpected reply %r" % line)

    def pipeline(self, cmds):
        self.send(cmds)
        return [self.reply() for _ in cmds]


def main():
    mode = sys.argv[1]
    if mode not in ("snap", "reload"):
        sys.exit("mode must be snap or reload")
    tools = json.loads(os.environ["VPH_TOOLS"])
    cli = os.path.join(os.path.dirname(tools["valkey-benchmark"]), "valkey-cli")
    env = dict(os.environ)
    pwf = os.environ.get("VPH_PASSWORD_FILE", "")
    pw = open(pwf).read().strip() if pwf and os.path.exists(pwf) else ""
    if pw:
        env["VALKEYCLI_AUTH"] = pw
    host, port = os.environ["VPH_HOST"], int(os.environ["VPH_PORT"])
    base = [cli, "-h", host, "-p", str(port)]

    def call(*args):
        return subprocess.run(base + list(args), env=env, capture_output=True, text=True, check=True).stdout

    if mode == "reload":
        t = time.time()
        c = Conn(host, port)
        if pw:
            c.pipeline([["AUTH", pw]])
        keys = ["s:%012d" % i for i in range(SETS)] + ["z:%012d" % i for i in range(ZSETS)]
        dumps = []
        for i in range(0, len(keys), BATCH):
            dumps += c.pipeline([["DUMP", k] for k in keys[i:i + BATCH]])
        if any(d is None for d in dumps):
            sys.exit("DUMP returned nil for %d keys" % sum(d is None for d in dumps))
        t_dump = time.time() - t
        c.pipeline([["FLUSHALL", "SYNC"]])
        for i in range(0, len(keys), BATCH):
            c.pipeline([["RESTORE", k, "0", d] for k, d in zip(keys[i:i + BATCH], dumps[i:i + BATCH])])
        print("reload keys %d dump_bytes %d dump_s %.2f total_s %.2f"
              % (len(keys), sum(map(len, dumps)), t_dump, time.time() - t))
    print(call("INFO", "keyspace").strip())
    print("zset encoding", call("OBJECT", "ENCODING", "z:%012d" % 0).strip(),
          "zcard", call("ZCARD", "z:%012d" % (ZSETS - 1)).strip(),
          "set encoding", call("OBJECT", "ENCODING", "s:%012d" % 0).strip(),
          "scard", call("SCARD", "s:%012d" % (SETS - 1)).strip())
    print(call("INFO", "memory"))
    print(call("MEMORY", "MALLOC-STATS"))
    with open(os.path.join(os.environ["VPH_OUT"], "result.json"), "w") as f:
        json.dump({"test": "step-" + mode, "ops_per_sec": 1.0}, f)


if __name__ == "__main__":
    main()
