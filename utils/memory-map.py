#!/usr/bin/env python3
"""Map a Valkey server's memory: jemalloc heap profile + jemalloc stats + smaps.

See utils/memory-map.md for usage and caveats. Standard library only.
"""

import argparse
import collections
import json
import math
import os
import re
import signal
import socket
import struct
import subprocess
import sys
import time

UPSTREAM = "https://github.com/valkey-io/valkey.git"
ARENAS_ALL = 4096  # MALLCTL_ARENAS_ALL: merged stats of all arenas.
ARENA_STATS = ["nthreads", "base", "internal", "small.allocated", "large.allocated",
               "pactive", "pdirty", "pmuzzy", "mapped", "retained", "resident",
               "tcache_bytes", "tcache_stashed_bytes"]
GLOBAL_STATS = ["stats.allocated", "stats.active", "stats.metadata", "stats.metadata_thp",
                "stats.resident", "stats.mapped", "stats.retained", "arenas.narenas",
                "arenas.page", "opt.prof", "opt.lg_prof_sample", "prof.active",
                "opt.dirty_decay_ms", "opt.muzzy_decay_ms"]
# Frames that only forward an allocation. The first frame outside these is the allocation site.
ALLOC_FILES = ("zmalloc.c", "zmalloc.h")
# Generic containers. Subsystems are charged to the first frame outside these.
GENERIC_FILES = ("sds.c", "sds.h", "adlist.c", "dict.c", "dict.h", "hashtable.c", "hashtable.h", "rax.c",
                 "listpack.c",
                 "quicklist.c", "intset.c", "ziplist.c", "kvstore.c", "vset.c", "util.c",
                 "hdr_histogram.c")
OTHER_ANON = "other anonymous (jemalloc and other mmap)"
ROOT_FUNCS = ("main", "start_thread", "_start", "__libc_start_main", "clone")


# ---------------------------------------------------------------- RESP client

class Conn:
    def __init__(self, host, port):
        self.sock = socket.create_connection((host, port), timeout=60)
        self.buf = b""

    def _line(self):
        while b"\r\n" not in self.buf:
            data = self.sock.recv(65536)
            if not data:
                raise ConnectionError("connection closed")
            self.buf += data
        line, self.buf = self.buf.split(b"\r\n", 1)
        return line

    def _exact(self, n):
        while len(self.buf) < n + 2:
            data = self.sock.recv(65536)
            if not data:
                raise ConnectionError("connection closed")
            self.buf += data
        out, self.buf = self.buf[:n], self.buf[n + 2:]
        return out

    def _reply(self):
        line = self._line()
        t, rest = line[:1], line[1:]
        if t == b"+":
            return rest.decode()
        if t == b"-":
            return RespError(rest.decode())
        if t == b":":
            return int(rest)
        if t == b"$":
            n = int(rest)
            return None if n < 0 else self._exact(n).decode(errors="replace")
        if t == b"*":
            n = int(rest)
            return None if n < 0 else [self._reply() for _ in range(n)]
        raise ValueError("unexpected reply %r" % line)

    def pipeline(self, cmds):
        out = b""
        for args in cmds:
            out += b"*%d\r\n" % len(args)
            for a in args:
                a = str(a).encode()
                out += b"$%d\r\n%s\r\n" % (len(a), a)
        self.sock.sendall(out)
        return [self._reply() for _ in cmds]

    def call(self, *args):
        r = self.pipeline([args])[0]
        if isinstance(r, RespError):
            raise r
        return r


class RespError(Exception):
    pass


def parse_info(text):
    out = {}
    for line in text.splitlines():
        if ":" in line and not line.startswith("#"):
            k, v = line.split(":", 1)
            out[k] = int(v) if re.match(r"^-?\d+$", v) else v
    return out


# ---------------------------------------------------------------- build / start / stop

def run(cmd, **kw):
    print("+ " + " ".join(cmd), file=sys.stderr)
    return subprocess.run(cmd, check=True, **kw)


def script_repo():
    try:
        return subprocess.check_output(["git", "-C", os.path.dirname(os.path.abspath(__file__)),
                                        "rev-parse", "--show-toplevel"],
                                       stderr=subprocess.DEVNULL).decode().strip()
    except subprocess.CalledProcessError:
        return None


def cmd_build(args):
    repo = args.repo or script_repo()
    if not repo:
        sys.exit("no git repo: pass --repo")
    sha = None
    if re.match(r"^[0-9a-f]{7,40}$", args.sha):
        r = subprocess.run(["git", "-C", repo, "rev-parse", "--verify", "-q", args.sha + "^{commit}"],
                           stdout=subprocess.PIPE)
        if r.returncode == 0:
            sha = r.stdout.decode().strip()
    if sha is None:
        run(["git", "-C", repo, "fetch", "-q", args.remote, args.sha])
        sha = subprocess.check_output(["git", "-C", repo, "rev-parse", "FETCH_HEAD"]).decode().strip()
    out = os.path.abspath(os.path.join(args.out, sha[:12]))
    server = os.path.join(out, "src", "valkey-server")
    if not os.path.exists(server):
        os.makedirs(out, exist_ok=True)
        archive = subprocess.Popen(["git", "-C", repo, "archive", sha], stdout=subprocess.PIPE)
        run(["tar", "-x", "-C", out], stdin=archive.stdout)
        if archive.wait() != 0:
            sys.exit("git archive failed")
        # deps/Makefile appends JEMALLOC_CONFIGURE_OPTS to jemalloc's ./configure line.
        log = os.path.join(out, "memory-map-build.log")
        with open(log, "w") as f:
            r = subprocess.run(["make", "-C", out, "-j%d" % os.cpu_count(),
                                "JEMALLOC_CONFIGURE_OPTS=--enable-prof"] + args.make_arg,
                               stdout=f, stderr=subprocess.STDOUT)
        if r.returncode != 0:
            sys.exit("build failed, see %s" % log)
        with open(os.path.join(out, ".memory-map-sha"), "w") as f:
            f.write(sha + "\n")
    print(out)
    return out


def ping(port, deadline):
    while time.time() < deadline:
        try:
            if Conn("127.0.0.1", port).call("PING") == "PONG":
                return True
        except (OSError, RespError):
            pass
        time.sleep(0.1)
    return False


def start_server(build, workdir, role, port, config, malloc_conf):
    d = os.path.join(workdir, role)
    os.makedirs(d, exist_ok=True)
    argv = [os.path.join(build, "src", "valkey-server"), "--port", str(port),
            "--dir", d, "--logfile", os.path.join(d, "server.log"), "--daemonize", "no",
            "--save", "", "--enable-debug-command", "local"]
    for c in config:
        k, _, v = c.partition(" ")
        argv += ["--" + k] + (v.split() if v else [])
    env = dict(os.environ)
    env.pop("JE_MALLOC_CONF", None)
    if malloc_conf:
        # The bundled jemalloc is built with --with-jemalloc-prefix=je_, so it reads
        # JE_MALLOC_CONF, not MALLOC_CONF (deps/jemalloc/src/jemalloc.c, case 3 of
        # obtain_malloc_conf()).
        env["JE_MALLOC_CONF"] = malloc_conf
    p = subprocess.Popen(argv, env=env, cwd=d, stdin=subprocess.DEVNULL,
                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
    if not ping(port, time.time() + 30):
        p.kill()
        sys.exit("%s server on port %d did not start; see %s/server.log" % (role, port, d))
    return {"role": role, "port": port, "pid": p.pid, "argv": argv, "malloc_conf": malloc_conf}


def session_path(workdir):
    return os.path.join(workdir, "session.json")


def load_session(workdir):
    with open(session_path(workdir)) as f:
        return json.load(f)


def cmd_start(args):
    workdir = os.path.abspath(args.workdir)
    os.makedirs(workdir, exist_ok=True)
    if os.path.exists(session_path(workdir)):
        sys.exit("%s already has a session; stop it first" % workdir)
    build = os.path.abspath(args.build)
    conf = "prof:true,prof_active:true,lg_prof_sample:%d,prof_prefix:%s/jeprof" % (
        args.lg_sample, workdir)
    servers = [start_server(build, workdir, "profiled", args.port, args.config, conf)]
    if not args.no_reference:
        servers.append(start_server(build, workdir, "reference", args.port + 1, args.config, None))
    sha = ""
    if os.path.exists(os.path.join(build, ".memory-map-sha")):
        sha = open(os.path.join(build, ".memory-map-sha")).read().strip()
    sess = {"build": build, "sha": sha, "config": args.config, "servers": servers}
    with open(session_path(workdir), "w") as f:
        json.dump(sess, f, indent=1)
    for s in servers:
        print("%s server pid %d port %d" % (s["role"], s["pid"], s["port"]))


def cmd_stop(args):
    sess = load_session(args.workdir)
    for s in sess["servers"]:
        try:
            os.kill(s["pid"], signal.SIGTERM)
        except ProcessLookupError:
            pass
    for s in sess["servers"]:
        for _ in range(100):
            try:
                os.kill(s["pid"], 0)
                time.sleep(0.1)
            except ProcessLookupError:
                break
    os.rename(session_path(args.workdir), session_path(args.workdir) + ".stopped")


def cmd_load(args):
    sess = load_session(args.workdir)
    for s in sess["servers"]:
        if args.cmd:
            subprocess.run(args.cmd.format(port=s["port"]), shell=True, check=True)
        else:
            c = Conn("127.0.0.1", s["port"])
            c.call("DEBUG", "POPULATE", args.keys, args.prefix, args.value_size)
        print("loaded %s server: dbsize %d" % (
            s["role"], Conn("127.0.0.1", s["port"]).call("DBSIZE")))


# ---------------------------------------------------------------- collection

def je_stats(c):
    c.call("DEBUG", "MALLCTL", "epoch", "1")
    names = list(GLOBAL_STATS)
    glob = dict(zip(names, c.pipeline([("DEBUG", "MALLCTL", n) for n in names])))
    glob = {k: (v if isinstance(v, int) else None) for k, v in glob.items()}
    narenas = glob["arenas.narenas"]
    init = c.pipeline([("DEBUG", "MALLCTL", "arena.%d.initialized" % i) for i in range(narenas)])
    ids = [i for i, v in enumerate(init) if v == 1] + [ARENAS_ALL]
    cmds = [("DEBUG", "MALLCTL", "stats.arenas.%d.%s" % (i, n)) for i in ids for n in ARENA_STATS]
    vals = c.pipeline(cmds)
    arenas = {}
    for k, (i, n) in enumerate([(i, n) for i in ids for n in ARENA_STATS]):
        arenas.setdefault(i, {})[n] = vals[k] if isinstance(vals[k], int) else None
    return glob, arenas


def read_smaps(pid):
    maps = []
    cur = None
    with open("/proc/%d/smaps" % pid) as f:
        for line in f:
            m = re.match(r"^([0-9a-f]+)-([0-9a-f]+) (\S+) ([0-9a-f]+) \S+ (\d+)\s*(.*)$", line)
            if m:
                cur = {"start": int(m.group(1), 16), "end": int(m.group(2), 16),
                       "perms": m.group(3), "offset": int(m.group(4), 16),
                       "inode": int(m.group(5)), "path": m.group(6).strip(), "rss": 0, "anon": 0}
                maps.append(cur)
            elif line.startswith("Rss:"):
                cur["rss"] = int(line.split()[1]) * 1024
            elif line.startswith("Anonymous:"):
                cur["anon"] = int(line.split()[1]) * 1024
    return maps


def elf_bss(path):
    """(is_dyn, [(start, end)]) of the zero-fill (bss) part of each PT_LOAD, as link-time addresses."""
    try:
        with open(path, "rb") as f:
            ehdr = f.read(64)
            if ehdr[:4] != b"\x7fELF" or ehdr[4] != 2:
                return False, []
            e_type, = struct.unpack_from("<H", ehdr, 16)
            phoff, = struct.unpack_from("<Q", ehdr, 32)
            phentsize, phnum = struct.unpack_from("<HH", ehdr, 54)
            f.seek(phoff)
            ph = f.read(phentsize * phnum)
    except OSError:
        return False, []
    out = []
    for i in range(phnum):
        p_type, _, _, p_vaddr, _, p_filesz, p_memsz, _ = struct.unpack_from("<IIQQQQQQ", ph, i * phentsize)
        if p_type == 1 and p_memsz > p_filesz:
            out.append((p_vaddr + p_filesz, p_vaddr + p_memsz))
    return e_type == 3, out


def resident_bytes(pid, start, end, page=4096):
    """Resident bytes in [start, end), from the present bit in /proc/<pid>/pagemap."""
    if end <= start:
        return 0
    with open("/proc/%d/pagemap" % pid, "rb") as f:
        f.seek(start // page * 8)
        data = f.read((end - start) // page * 8)
    return sum(1 for (e,) in struct.iter_unpack("<Q", data) if e >> 63) * page


def classify_smaps(maps, exe, pid, page=4096):
    """Return {category: [rss, count]}. Anonymous mappings are classified by their neighbours,
    and bss ranges (from the ELF program headers) are split out with pagemap, since the kernel
    merges a bss VMA with an adjacent anonymous mmap."""
    cats = collections.OrderedDict()

    def add(cat, rss, n=1):
        cats.setdefault(cat, [0, 0])
        cats[cat][0] += rss
        cats[cat][1] += n

    bss = []  # (start, end, owner)
    for path in set(m["path"] for m in maps if m["path"].startswith("/")):
        segs = [m for m in maps if m["path"] == path]
        dyn, ranges = elf_bss(path)
        bias = min(m["start"] - m["offset"] for m in segs) if dyn else 0
        for a, b in ranges:
            a = -(-(bias + a) // page) * page  # The partial page before is file-backed.
            b = -(-(bias + b) // page) * page
            if b > a:
                bss.append((a, b, path))
    for i, m in enumerate(maps):
        path = m["path"]
        prev = maps[i - 1] if i > 0 else None
        nxt = maps[i + 1] if i + 1 < len(maps) else None
        if path == exe:
            add("binary: file-backed (text, rodata, data)", m["rss"])
            continue
        if path == "[heap]":
            add("brk heap (libc malloc)", m["rss"])
            continue
        if path == "[stack]":
            add("main thread stack", m["rss"])
            continue
        if path.startswith("["):
            add("kernel-provided (%s)" % path, m["rss"])
            continue
        if path:
            kind = "shared libraries" if ".so" in os.path.basename(path) else "other file mappings"
            add(kind + ": file-backed", m["rss"])
            continue
        if m["perms"].startswith("---"):
            add("guard / reserved (PROT_NONE)", m["rss"])
            continue
        rss = m["rss"]
        for a, b, owner in bss:
            lo, hi = max(a, m["start"]), min(b, m["end"])
            if lo < hi:
                r = resident_bytes(pid, lo, hi, page) if (lo, hi) != (m["start"], m["end"]) else rss
                add("binary: bss" if owner == exe else "shared libraries: bss", r)
                rss -= r
        if (lo_hi_covered(bss, m)):
            continue
        if prev and not prev["path"] and prev["perms"].startswith("---") and prev["end"] == m["start"]:
            add("thread stacks", rss)
        elif (nxt and not nxt["path"] and nxt["perms"].startswith("---") and nxt["start"] == m["end"]
              and m["start"] % (64 << 20) == 0):
            add("libc malloc thread arenas", rss)
        else:
            add(OTHER_ANON, rss)
    return cats


def lo_hi_covered(bss, m):
    return any(a <= m["start"] and m["end"] <= b for a, b, _ in bss)


def snapshot_server(s, path_prefix, want_heap):
    c = Conn("127.0.0.1", s["port"])
    info = parse_info(c.call("INFO", "everything"))
    pid = info["process_id"]
    glob, arenas = je_stats(c)
    heap = None
    if want_heap and glob.get("opt.prof") == 1 and glob.get("prof.active") == 1:
        heap = path_prefix + ".heap"
        r = c.call("DEBUG", "MALLCTL-STR", "prof.dump", heap)
        if r != "OK":
            sys.exit("prof.dump failed: %r" % r)
    exe = os.readlink("/proc/%d/exe" % pid)
    maps = read_smaps(pid)
    nthreads = len(os.listdir("/proc/%d/task" % pid))
    info_after = parse_info(c.call("INFO", "memory"))
    return {"role": s.get("role", "attached"), "port": s["port"], "pid": pid, "exe": exe,
            "info": info, "used_memory_after": info_after["used_memory"],
            "je": glob, "arenas": {str(k): v for k, v in arenas.items()},
            "smaps": classify_smaps(maps, exe, pid, glob["arenas.page"] or 4096),
            "rss_smaps": sum(m["rss"] for m in maps),
            "threads": nthreads, "heap": heap}


# ---------------------------------------------------------------- heap profile

def parse_heap(path):
    stacks = []
    maps = []
    with open(path) as f:
        lines = f.read().splitlines()
    m = re.match(r"heap_v2/(\d+)", lines[0])
    if not m:
        sys.exit("%s: not a jemalloc heap_v2 profile" % path)
    period = int(m.group(1))
    i = 1
    while i < len(lines):
        line = lines[i]
        if line.startswith("@ "):
            addrs = [int(a, 16) for a in line[2:].split()]
            t = re.match(r"\s*t\*: (\d+): (\d+)", lines[i + 1])
            objs, size = int(t.group(1)), int(t.group(2))
            if objs and period > 1:
                # Same unsampling as jeprof's AdjustSamples for heap_v2.
                ratio = (size / objs) / period
                scale = 1 / (1 - math.exp(-ratio))
                objs, size = int(objs * scale), int(size * scale)
            if objs:
                stacks.append((addrs, objs, size))
            i += 2
            continue
        if line.startswith("MAPPED_LIBRARIES"):
            for ml in lines[i + 1:]:
                mm = re.match(r"^([0-9a-f]+)-([0-9a-f]+) \S+ ([0-9a-f]+) \S+ \d+\s+(/.*)$", ml)
                if mm:
                    maps.append((int(mm.group(1), 16), int(mm.group(2), 16),
                                 int(mm.group(3), 16), mm.group(4).strip()))
            break
        i += 1
    return period, stacks, maps


def symbolize(addrs, maps):
    """addr -> list of (func, file, line), innermost inline frame first. Uses addr2line, as jeprof does."""
    by_obj = collections.defaultdict(list)
    bias = {}
    for path in set(m[3] for m in maps):
        segs = [m for m in maps if m[3] == path]
        bias[path] = min(s[0] - s[2] for s in segs) if elf_bss(path)[0] else 0
    out = {}
    for a in addrs:
        obj = next((m[3] for m in maps if m[0] <= a < m[1]), None)
        if obj and os.path.exists(obj):
            by_obj[obj].append(a)
        else:
            out[a] = [("0x%x" % a, "", 0)]
    for obj, lst in by_obj.items():
        inp = "".join("0x%x\n" % (a - bias[obj]) for a in lst)
        res = subprocess.run(["addr2line", "-a", "-f", "-i", "-C", "-e", obj], input=inp.encode(),
                             stdout=subprocess.PIPE, check=True).stdout.decode().splitlines()
        idx = -1
        k = 0
        while k < len(res):
            if re.match(r"^0x[0-9a-f]+$", res[k]):
                idx += 1
                out[lst[idx]] = []
                k += 1
                continue
            func, loc = res[k], res[k + 1] if k + 1 < len(res) else "??:0"
            k += 2
            f, _, ln = loc.rpartition(":")
            ln = re.sub(r"\D.*$", "", ln)
            if func == "??":
                func = "%s+0x%x" % (os.path.basename(obj), lst[idx] - bias[obj])
            out[lst[idx]].append((func, "" if f == "??" else f, int(ln or 0)))
    return out


def norm_file(f):
    if not f:
        return ""
    if "/deps/" in f:
        return "deps/" + f.split("/deps/", 1)[1]
    if "/src/" in f:
        return "src/" + f.rsplit("/src/", 1)[1]
    return f if "/" not in f else os.path.basename(f)


def frame_label(fr):
    func, f, ln = fr
    return "%s (%s:%d)" % (func, norm_file(f), ln) if f else func


def is_alloc_frame(fr):
    func, f, _ = fr
    nf = norm_file(f)
    if nf.startswith("deps/jemalloc/") or os.path.basename(nf) in ALLOC_FILES:
        return True
    return not f and (func.startswith("je_") or func.startswith("prof_") or
                      func.startswith("imalloc") or func.startswith("libgcc"))


def subsystem_of(frames):
    for fr in frames:
        nf = norm_file(fr[1])
        if not nf or os.path.basename(nf) in GENERIC_FILES:
            continue
        if nf.startswith("deps/"):
            return "/".join(nf.split("/")[:2])
        return nf
    return "(unknown)"


def profile_aggregate(heap_path):
    period, stacks, maps = parse_heap(heap_path)
    uniq = set()
    for addrs, _, _ in stacks:
        for k, a in enumerate(addrs):
            uniq.add(a if k == 0 else a - 1)  # Return address -> call instruction.
    sym = symbolize(sorted(uniq), maps)
    subsys = collections.Counter()
    subsys_objs = collections.Counter()
    sites = collections.Counter()
    sites_objs = collections.Counter()
    full = collections.Counter()
    full_objs = collections.Counter()
    total = objs_total = 0
    for addrs, objs, size in stacks:
        frames = []
        for k, a in enumerate(addrs):
            frames += sym.get(a if k == 0 else a - 1, [])
        user = [fr for fr in frames if not is_alloc_frame(fr)]
        site = frame_label(user[0]) if user else "(allocator internal)"
        ss = subsystem_of(user)
        trimmed = []
        for fr in user:
            if fr[0] in ROOT_FUNCS:
                break
            trimmed.append(frame_label(fr))
        key = " <- ".join(trimmed[:12]) or site
        subsys[ss] += size
        subsys_objs[ss] += objs
        sites[site] += size
        sites_objs[site] += objs
        full[key] += size
        full_objs[key] += objs
        total += size
        objs_total += objs
    return {
        "period": period, "bytes": total, "objects": objs_total,
        "subsystems": {k: [v, subsys_objs[k]] for k, v in subsys.items()},
        "sites": {k: [v, sites_objs[k]] for k, v in sites.items()},
        "stacks": {k: [v, full_objs[k]] for k, v in full.most_common(200)},
    }


def jeprof_views(exe, heap, prefix):
    """Keep the bundled jeprof's own views next to the dump: flat text and collapsed stacks."""
    jeprof = os.path.join(os.path.dirname(os.path.dirname(exe)), "deps", "jemalloc", "bin", "jeprof")
    if not os.path.exists(jeprof):
        return
    for mode, suffix in (("--text", ".jeprof.txt"), ("--collapsed", ".collapsed")):
        with open(prefix + suffix, "w") as f:
            subprocess.run(["perl", jeprof, mode, "--show_bytes", "--inuse_space", exe, heap],
                           stdout=f, stderr=subprocess.DEVNULL)


# ---------------------------------------------------------------- snapshot

def cmd_snapshot(args):
    if args.workdir:
        workdir = os.path.abspath(args.workdir)
        sess = load_session(workdir)
        servers = sess["servers"]
    else:
        workdir = os.path.abspath(args.out)
        os.makedirs(workdir, exist_ok=True)
        sess = {"config": [], "sha": ""}
        servers = [{"role": "attached", "port": args.port}]
        if args.ref_port:
            servers.append({"role": "reference", "port": args.ref_port})
    prefix = os.path.join(workdir, args.name)
    snaps = [snapshot_server(s, prefix, s["role"] != "reference") for s in servers]
    prof = next((s for s in snaps if s["heap"]), None)
    result = {"name": args.name, "time": time.strftime("%Y-%m-%d %H:%M:%S"), "sha": sess.get("sha", ""),
              "config": sess.get("config", []), "servers": snaps, "profile": None}
    if prof:
        result["profile"] = profile_aggregate(prof["heap"])
        result["profile"]["role"] = prof["role"]
        jeprof_views(prof["exe"], prof["heap"], prefix)
    with open(prefix + ".json", "w") as f:
        json.dump(result, f, indent=1)
    text = render(result, args.top)
    with open(prefix + ".txt", "w") as f:
        f.write(text)
    print(text)
    print("wrote %s.{json,txt}%s" % (prefix, ",.heap" if prof else ""), file=sys.stderr)


# ---------------------------------------------------------------- report

def h(n):
    if n is None:
        return "-"
    a = abs(n)
    for unit, div in (("GiB", 1 << 30), ("MiB", 1 << 20), ("KiB", 1 << 10)):
        if a >= div:
            return "%.1f %s" % (n / div, unit)
    return "%d B" % n


def table(rows, header):
    w = [max(len(str(r[i])) for r in rows + [header]) for i in range(len(header))]
    fmt = "  ".join("%%-%ds" % w[0] if i == 0 else "%%%ds" % w[i] for i in range(len(header)))
    out = [fmt % tuple(header)]
    out += [fmt % tuple(r) for r in rows]
    return "\n".join("  " + x for x in out)


def accounting(s):
    """Explain the server's RSS. smaps partitions RSS exactly; jemalloc's stats explain the
    anonymous memory left over, but stats.resident is an upper bound (untouched pages count)."""
    je = s["je"]
    page = je["arenas.page"] or 4096
    merged = s["arenas"][str(ARENAS_ALL)]
    allocated, active = je["stats.allocated"], je["stats.active"]
    tcache = (merged["tcache_bytes"] or 0) + (merged["tcache_stashed_bytes"] or 0)
    resident = je["stats.resident"]
    rows = [
        ("jemalloc: live allocations (stats.allocated - tcache)", h(allocated - tcache)),
        ("jemalloc: free objects cached in thread caches (tcache_bytes)", h(tcache)),
        ("jemalloc: free space in active pages (active - allocated)", h(active - allocated)),
        ("jemalloc: dirty pages awaiting purge (pdirty)", h((merged["pdirty"] or 0) * page)),
        ("jemalloc: metadata (stats.metadata)", h(je["stats.metadata"])),
        ("jemalloc: = resident upper bound (stats.resident)", h(resident)),
        ("jemalloc: muzzy pages (MADV_FREE'd, not in stats.resident)", h((merged["pmuzzy"] or 0) * page)),
        ("", ""),
    ]
    total = 0
    for cat, (rss, n) in s["smaps"].items():
        if cat != OTHER_ANON:
            rows.append(("smaps: %s [%d]" % (cat, n), h(rss)))
            total += rss
    other = s["smaps"].get(OTHER_ANON, [0, 0])
    total += other[0]
    rows.append(("smaps: other anonymous, i.e. jemalloc's real RSS [%d]" % other[1], h(other[0])))
    rows.append(("smaps: = RSS" + ("" if total == s["rss_smaps"] else " (sum %s)" % h(total)),
                 h(s["rss_smaps"])))
    rows.append(("", ""))
    rest = resident - other[0]
    rows.append(("REMAINDER: jemalloc resident bound - its real RSS" if rest >= 0 else
                 "UNEXPLAINED: anonymous RSS jemalloc does not account for", h(abs(rest))))
    return rows, rest


def arena_rows(s):
    page = s["je"]["arenas.page"] or 4096
    rows = []
    for k, a in sorted(s["arenas"].items(), key=lambda x: int(x[0])):
        name = "all" if int(k) == ARENAS_ALL else k
        live = (a["small.allocated"] or 0) + (a["large.allocated"] or 0)
        rows.append((name, a["nthreads"], h(a["base"]), h(a["internal"]), h(live),
                     h((a["pactive"] or 0) * page), h((a["pdirty"] or 0) * page),
                     h((a["pmuzzy"] or 0) * page), h(a["tcache_bytes"]), h(a["resident"]),
                     h(a["mapped"])))
    return rows


def render(r, top=15):
    out = []
    cfg = ", ".join(r["config"]) or "defaults"
    out.append("# Memory map: %s  (%s, sha %s, config: %s)" % (r["name"], r["time"], r["sha"][:12] or "?", cfg))
    p = r["profile"]
    if p:
        out.append("")
        out.append("## Heap profile (%s server, sample period %d B): %s live in %d allocations"
                   % (p["role"], p["period"], h(p["bytes"]), p["objects"]))
        for title, key in (("By subsystem (first frame outside allocator and generic containers)", "subsystems"),
                           ("By allocation site (first frame outside zmalloc/jemalloc)", "sites")):
            out.append("")
            out.append("### " + title)
            items = sorted(p[key].items(), key=lambda x: -x[1][0])
            rows = [(k[:110], h(v[0]), v[1], "%.1f%%" % (100.0 * v[0] / max(p["bytes"], 1)))
                    for k, v in items[:top]]
            rest = items[top:]
            if rest:
                rows.append(("(%d more)" % len(rest), h(sum(v[0] for _, v in rest)),
                             sum(v[1] for _, v in rest), ""))
            out.append(table(rows, ("", "bytes", "objs", "share")))
        out.append("")
        out.append("### Biggest call stacks (leaf first)")
        for k, v in sorted(p["stacks"].items(), key=lambda x: -x[1][0])[:top]:
            out.append("  %10s %6d  %s" % (h(v[0]), v[1], k))
    for s in r["servers"]:
        info = s["info"]
        je = s["je"]
        out.append("")
        out.append("## RSS accounting: %s server (pid %d, %d threads, prof %s, lg_prof_sample %s)"
                   % (s["role"], s["pid"], s["threads"], "on" if je["opt.prof"] == 1 else "off",
                      je["opt.lg_prof_sample"]))
        if je["opt.prof"] == 1 and (je["opt.lg_prof_sample"] or 0) < 14:
            out.append("  WARNING: profiling with lg_prof_sample < 14 bumps sampled small allocations to"
                       " 16 KiB extents; jemalloc stats and RSS of this server are inflated. Use the"
                       " reference server's accounting.")
        rows, unexplained = accounting(s)
        out.append(table(rows, ("", "bytes")))
        out.append("")
        out.append("  INFO memory: used_memory %s (after dump %s), used_memory_startup %s, "
                   "allocator_allocated %s, allocator_active %s, allocator_resident %s, "
                   "used_memory_rss %s" % (
                       h(info["used_memory"]), h(s["used_memory_after"]), h(info["used_memory_startup"]),
                       h(info["allocator_allocated"]), h(info["allocator_active"]),
                       h(info["allocator_resident"]), h(info["used_memory_rss"])))
        n_init = len(s["arenas"]) - 1
        out.append("  arenas: %d initialized of %d (narenas); dirty_decay_ms %s, muzzy_decay_ms %s"
                   % (n_init, je["arenas.narenas"], je["opt.dirty_decay_ms"], je["opt.muzzy_decay_ms"]))
        out.append(table(arena_rows(s), ("arena", "thr", "base", "internal", "live", "active",
                                         "dirty", "muzzy", "tcache", "resident", "mapped")))
    if p:
        ref = next((s for s in r["servers"] if s["role"] == "reference"), r["servers"][0])
        out.append("")
        out.append("## Profile vs. %s server: profile %s, stats.allocated %s, used_memory %s"
                   % (ref["role"], h(p["bytes"]), h(ref["je"]["stats.allocated"]),
                      h(ref["info"]["used_memory"])))
    return "\n".join(out) + "\n"


def cmd_report(args):
    with open(args.snapshot) as f:
        print(render(json.load(f), args.top))


# ---------------------------------------------------------------- diff

def flat_accounting(s):
    out = collections.OrderedDict()
    je = s["je"]
    page = je["arenas.page"] or 4096
    m = s["arenas"][str(ARENAS_ALL)]
    tc = (m["tcache_bytes"] or 0) + (m["tcache_stashed_bytes"] or 0)
    out["jemalloc live (allocated - tcache)"] = je["stats.allocated"] - tc
    out["jemalloc tcache"] = tc
    out["jemalloc active - allocated"] = je["stats.active"] - je["stats.allocated"]
    out["jemalloc dirty"] = (m["pdirty"] or 0) * page
    out["jemalloc muzzy"] = (m["pmuzzy"] or 0) * page
    out["jemalloc metadata"] = je["stats.metadata"]
    out["jemalloc resident"] = je["stats.resident"]
    out["jemalloc arenas initialized"] = len(s["arenas"]) - 1
    for cat, (rss, _) in s["smaps"].items():
        out["smaps: " + cat] = rss
    out["RSS"] = s["rss_smaps"]
    out["used_memory"] = s["info"]["used_memory"]
    return out


def diff_rows(a, b, top, fmt=h):
    keys = set(a) | set(b)
    d = [(k, a.get(k, 0), b.get(k, 0)) for k in keys]
    d = [x for x in d if x[1] != x[2]]
    d.sort(key=lambda x: -abs(x[2] - x[1]))
    return [(k[:110], fmt(x), fmt(y), ("+" if y >= x else "") + fmt(y - x)) for k, x, y in d[:top]]


def cmd_diff(args):
    with open(args.a) as f:
        a = json.load(f)
    with open(args.b) as f:
        b = json.load(f)
    for r, path in ((a, args.a), (b, args.b)):
        r["name"] = "/".join(os.path.splitext(os.path.abspath(path))[0].split("/")[-2:])
    out = ["# Diff: %s -> %s" % (a["name"], b["name"])]
    pa, pb = a["profile"], b["profile"]
    if pa and pb:
        out.append("")
        out.append("## Heap profile: %s -> %s (%+d allocations)" % (h(pa["bytes"]), h(pb["bytes"]),
                                                                   pb["objects"] - pa["objects"]))
        for title, key in (("By subsystem", "subsystems"), ("By allocation site", "sites"),
                           ("By call stack", "stacks")):
            ra = {k: v[0] for k, v in pa[key].items()}
            rb = {k: v[0] for k, v in pb[key].items()}
            out.append("")
            out.append("### " + title)
            out.append(table(diff_rows(ra, rb, args.top), ("", a["name"], b["name"], "delta")))
    for role in ("reference", "profiled", "attached"):
        sa = next((s for s in a["servers"] if s["role"] == role), None)
        sb = next((s for s in b["servers"] if s["role"] == role), None)
        if not (sa and sb):
            continue
        fa, fb = flat_accounting(sa), flat_accounting(sb)
        out.append("")
        out.append("## RSS accounting: %s server" % role)
        rows = [(k, h(fa.get(k, 0)) if "initialized" not in k else fa.get(k, 0),
                 h(fb.get(k, 0)) if "initialized" not in k else fb.get(k, 0),
                 h(fb.get(k, 0) - fa.get(k, 0)) if "initialized" not in k else fb.get(k, 0) - fa.get(k, 0))
                for k in list(fa) + [k for k in fb if k not in fa]]
        out.append(table(rows, ("", a["name"], b["name"], "delta")))
    print("\n".join(out))


# ---------------------------------------------------------------- run (all steps)

def cmd_run(args):
    build = args.build or cmd_build(args)
    args.build = build
    cmd_start(args)
    try:
        time.sleep(args.settle)
        args.name = "startup"
        cmd_snapshot(args)
        if args.keys or args.cmd:
            cmd_load(args)
            time.sleep(args.settle)
            args.name = "loaded"
            cmd_snapshot(args)
            args.a = os.path.join(args.workdir, "startup.json")
            args.b = os.path.join(args.workdir, "loaded.json")
            cmd_diff(args)
    finally:
        if not args.keep:
            cmd_stop(args)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd_name")

    def build_args(p):
        p.add_argument("--sha", default="unstable", help="commit or ref (default: upstream unstable)")
        p.add_argument("--repo", help="local git repo to fetch into (default: the one holding this script)")
        p.add_argument("--remote", default=UPSTREAM, help="where to fetch refs that are not local")
        p.add_argument("--out", default=os.path.expanduser("~/.cache/valkey-memory-map"))
        p.add_argument("--make-arg", action="append", default=[], help="extra make argument")

    def start_args(p):
        p.add_argument("--workdir", required=True)
        p.add_argument("--port", type=int, default=27100, help="profiled server; reference is port+1")
        p.add_argument("--config", action="append", default=[], help="server option, e.g. 'io-threads 8'")
        p.add_argument("--lg-sample", type=int, default=0, help="lg_prof_sample (0: every allocation)")
        p.add_argument("--no-reference", action="store_true",
                       help="do not start the non-profiled twin used for RSS accounting")

    def load_args(p):
        p.add_argument("--keys", type=int, default=0, help="DEBUG POPULATE this many keys")
        p.add_argument("--value-size", type=int, default=100)
        p.add_argument("--prefix", default="key")
        p.add_argument("--cmd", help="shell command to load each server; {port} is substituted")

    p = sub.add_parser("build", help="build valkey with jemalloc --enable-prof")
    build_args(p)
    p.set_defaults(func=cmd_build)

    p = sub.add_parser("start", help="start a profiled server and a non-profiled reference twin")
    p.add_argument("--build", required=True, help="directory printed by 'build'")
    start_args(p)
    p.set_defaults(func=cmd_start)

    p = sub.add_parser("load", help="load data into the session's servers")
    p.add_argument("--workdir", required=True)
    load_args(p)
    p.set_defaults(func=lambda a: cmd_load(a) if (a.keys or a.cmd) else sys.exit("--keys or --cmd"))

    p = sub.add_parser("snapshot", help="dump a heap profile and account for RSS, at any time")
    p.add_argument("name")
    p.add_argument("--workdir", help="session directory from 'start'")
    p.add_argument("--port", type=int, help="attach to a server not started by this tool")
    p.add_argument("--ref-port", type=int, help="with --port: non-profiled twin for accounting")
    p.add_argument("--out", default=".", help="with --port: where to write the snapshot")
    p.add_argument("--top", type=int, default=15)
    p.set_defaults(func=lambda a: cmd_snapshot(a) if (a.workdir or a.port) else sys.exit("--workdir or --port"))

    p = sub.add_parser("report", help="re-render a snapshot")
    p.add_argument("snapshot")
    p.add_argument("--top", type=int, default=15)
    p.set_defaults(func=cmd_report)

    p = sub.add_parser("diff", help="compare two snapshots (times, SHAs or configs)")
    p.add_argument("a")
    p.add_argument("b")
    p.add_argument("--top", type=int, default=15)
    p.set_defaults(func=cmd_diff)

    p = sub.add_parser("stop", help="stop the session's servers")
    p.add_argument("--workdir", required=True)
    p.set_defaults(func=cmd_stop)

    p = sub.add_parser("run", help="build, start, snapshot startup, optionally load, snapshot, diff, stop")
    build_args(p)
    p.add_argument("--build", help="skip building; use this build directory")
    start_args(p)
    load_args(p)
    p.add_argument("--settle", type=float, default=1.0, help="seconds to wait before each snapshot")
    p.add_argument("--keep", action="store_true", help="leave the servers running")
    p.add_argument("--top", type=int, default=15)
    p.set_defaults(func=cmd_run)

    args = ap.parse_args()
    if not getattr(args, "func", None):
        ap.print_help()
        sys.exit(1)
    args.func(args)


if __name__ == "__main__":
    main()
