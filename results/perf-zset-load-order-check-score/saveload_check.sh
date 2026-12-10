#!/usr/bin/env bash
# Desktop correctness check: base saves random zsets, base and cand each load the RDB; every
# ZRANGE WITHSCORES, ZRANK and ZSCORE must match. Usage: saveload_check.sh BASE_SRC CAND_SRC
set -euo pipefail
B=$1 C=$2 W=/tmp/zlocs-chk P=23410
rm -rf $W; mkdir -p $W
CLI="$B/valkey-cli -p $P"
start() { "$1/valkey-server" --port $P --dir $W --dbfilename d.rdb --save "" --daemonize yes --pidfile $W/s.pid --logfile $W/s.log; for i in $(seq 600); do $CLI info persistence 2>/dev/null | grep -q '^loading:0' && return; sleep 0.1; done; exit 1; }
stop() { local pid; pid=$(cat $W/s.pid); kill "$pid"; while kill -0 "$pid" 2>/dev/null; do sleep 0.1; done; }
dump() {  # ZRANGE WITHSCORES, ZRANK and ZSCORE of every member of every key
  python3 -I - "$B/valkey-cli" $P <<'PY'
import subprocess, sys
cli, port = sys.argv[1], sys.argv[2]
def run(cmds):
    return subprocess.run([cli, "-p", port], input="".join(cmds).encode(), capture_output=True).stdout.decode(errors="replace").splitlines()
keys = sorted(run(["KEYS zk:*\n"]))
for k in keys:
    out = run(["ZRANGE %s 0 -1 WITHSCORES\n" % k])
    print(k, len(out) // 2); print("\n".join(out))
    mem = out[0::2]
    print("\n".join(run(["ZRANK %s \"%s\"\nZSCORE %s \"%s\"\n" % (k, m, k, m) for m in mem])))
PY
}
start "$B"
python3 -I - <<'PY' | $CLI --pipe
import random
r = random.Random(76)
special = ["-inf", "+inf", "0", "-0", "1e300", "-1e-300", "1", "-1", "2.5"]
def resp(*a):
    return "*%d\r\n" % len(a) + "".join("$%d\r\n%s\r\n" % (len(x.encode()), x) for x in a)
out = []
for i in range(300):
    n = r.randint(5, 5000)
    args = []
    for j in range(n):
        c = r.random()
        s = r.choice(special) if c < 0.3 else str(r.randint(-5, 5)) if c < 0.6 else repr(r.uniform(-1e6, 1e6))
        kind = r.random()
        m = str(r.randint(0, 10**6)) if kind < 0.3 else ("m%d" % j) * r.randint(0, 10) if kind < 0.9 else "x%d" % j
        args += [s, m + ":%d" % j]
    for j in range(0, len(args), 200):
        out.append(resp("ZADD", "zk:%d" % i, *args[j:j + 200]))
print("".join(out), end="")
PY
dump > $W/ref.txt; $CLI save >/dev/null; stop
start "$B"; dump > $W/base.txt; stop
start "$C"; dump > $W/cand.txt; $CLI info persistence | grep -E "loading|rdb_last_load_keys_loaded"; stop
md5sum $W/ref.txt $W/base.txt $W/cand.txt; wc -l $W/ref.txt
cmp $W/ref.txt $W/cand.txt && cmp $W/ref.txt $W/base.txt && echo SAVELOAD-IDENTICAL
