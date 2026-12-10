"""vph custom workload for zset-bulk-load-other-paths (PREFIX/ZSETS env added by zset-load-order-check-score): RESTORE throughput of BTREE zsets.

vph servers run with DEBUG disabled (vph owns enable-debug-command), so RDB load is timed through
RESTORE, which runs the same rdbLoadObject zset branch on a DUMP payload. Untimed: DUMP every
z:<12d> key of the fill_zr.py dataset (10000 BTREE zsets x 600). Then CONNS connections, one
thread each, send pipelined batches of BATCH `RESTORE z:<i> 0 <payload> REPLACE` over keys in
random order for VPH_WARMUP s (not counted) plus VPH_DURATION s (counted).
ops_per_sec = restores per second in the counted window; latency_ms = per-batch round trip
divided by BATCH (p50, p99 over batches).
"""
import json
import os
import random
import socket
import statistics
import threading
import time

ZSETS = int(os.environ.get("ZSETS", "10000"))
PREFIX = os.environ.get("PREFIX", "z:").encode()
CONNS = int(os.environ.get("CONNS", "4"))
BATCH = int(os.environ.get("BATCH", "8"))


def enc(*args):
    return b"*%d\r\n" % len(args) + b"".join(b"$%d\r\n%s\r\n" % (len(a), a) for a in args)


def connect():
    s = socket.create_connection((os.environ["VPH_HOST"], int(os.environ["VPH_PORT"])))
    s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
    return s, s.makefile("rb")


def read_reply(f):
    line = f.readline()
    if line[:1] == b"$":
        n = int(line[1:])
        if n < 0:
            return None
        data = f.read(n + 2)
        return data[:-2]
    if line[:1] == b"-":
        raise RuntimeError(line.decode(errors="replace").strip())
    return line.strip()


def main():
    warm = float(os.environ.get("VPH_WARMUP", "5"))
    dur = float(os.environ.get("VPH_DURATION", "30"))
    s, f = connect()
    cmds = []
    for i in range(ZSETS):
        key = PREFIX + b"%012d" % i
        s.sendall(enc(b"OBJECT", b"ENCODING", key) + enc(b"DUMP", key))
        encoding, payload = read_reply(f), read_reply(f)
        if encoding != b"btree" or payload is None:
            raise RuntimeError("%s: encoding %r, payload %r" % (key, encoding, payload is not None))
        cmds.append(enc(b"RESTORE", key, b"0", payload, b"REPLACE"))
    print("dumped %d zsets, %d payload bytes" % (len(cmds), sum(len(c) for c in cmds)), flush=True)

    start = time.perf_counter()
    t0, t1 = start + warm, start + warm + dur
    counts, lats = [0] * CONNS, [[] for _ in range(CONNS)]

    errors = []

    def worker(idx):
        try:
            run(idx)
        except Exception as e:  # a thread's exception would not fail the script
            errors.append(repr(e))

    def run(idx):
        sock, fh = connect()
        rnd = random.Random(idx)
        while True:
            batch = b"".join(cmds[rnd.randrange(ZSETS)] for _ in range(BATCH))
            t = time.perf_counter()
            if t >= t1:
                break
            sock.sendall(batch)
            for _ in range(BATCH):
                r = read_reply(fh)
                if r != b"+OK":
                    raise RuntimeError("RESTORE replied %r" % r)
            e = time.perf_counter()
            if t >= t0 and e <= t1:
                counts[idx] += BATCH
                lats[idx].append((e - t) * 1000 / BATCH)
        sock.close()

    threads = [threading.Thread(target=worker, args=(i,)) for i in range(CONNS)]
    for t in threads:
        t.start()
    for t in threads:
        t.join()
    if errors:
        raise RuntimeError("worker failed: %s" % errors[0])
    all_lat = sorted(x for l in lats for x in l)
    s.sendall(enc(b"OBJECT", b"ENCODING", PREFIX + b"%012d" % 0) + enc(b"ZCARD", PREFIX + b"%012d" % 0))
    print("after:", PREFIX, "0 encoding", read_reply(f), "zcard", read_reply(f))
    res = {"test": "RESTORE zset REPLACE", "ops_per_sec": sum(counts) / dur, "requests": sum(counts),
           "latency_ms": {"p50": statistics.median(all_lat), "p99": all_lat[int(len(all_lat) * 0.99)],
                          "avg": statistics.mean(all_lat)}}
    with open(os.path.join(os.environ["VPH_OUT"], "result.json"), "w") as out:
        json.dump(res, out)
    print(json.dumps(res))


if __name__ == "__main__":
    main()
