#!/usr/bin/env python3
"""frames.py BASE.folded.gz CAND.folded.gz [--top N] [--thread valkey-server]

Main-thread self and inclusive shares, base vs cand, for one workload. Inclusive counts a frame
once per stack. Prints the union of each side's top N, sorted by max share, as markdown tables.
"""
import argparse, collections, gzip, re


BUCKETS = {"call", "readQueryFromClient", "connSocketRead", "writeToClient", "beforeSleep",
           "epoll_wait", "lookupKey", "processClientsCommandsBatch", "prefetchCommands"}


def norm(x):
    x = re.sub(r"_\[[kj]\]$", "", x)
    return re.sub(r"(\.(constprop|part|lto_priv|isra|cold)\.\d+)+$", "", x)


def load(path, thread):
    selfc, incl, tot = collections.Counter(), collections.Counter(), 0
    with gzip.open(path, "rt", errors="replace") as f:
        for line in f:
            stack, _, n = line.rstrip("\n").rpartition(" ")
            fr = stack.split(";")
            if not fr or fr[0] != thread:
                continue
            n = int(n); tot += n
            kleaf = fr[-1].endswith("_[k]")
            fr = [norm(x) for x in fr[1:]]
            if fr:
                selfc[fr[-1]] += n
            if "call" in fr:  # inclusive: frames under call(), plus top-level buckets
                for x in set(fr[fr.index("call") + 1:]):
                    incl[x] += n
            for x in BUCKETS.intersection(fr):
                incl["[" + x + "]"] += n
            if kleaf:
                incl["[kernel leaf]"] += n
    return selfc, incl, tot


def table(title, a, at, b, bt, top, skip=()):
    keys = [k for k, _ in a.most_common(top + len(skip))] + [k for k, _ in b.most_common(top + len(skip))]
    keys = [k for k in dict.fromkeys(keys) if k not in skip]
    keys.sort(key=lambda k: -max(a[k] / at, b[k] / bt))
    print(f"\n{title}\n\n| frame | base % | cand % | delta pts |\n|---|---|---|---|")
    for k in keys[:top]:
        x, y = 100 * a[k] / at, 100 * b[k] / bt
        print(f"| `{k[:70]}` | {x:.1f} | {y:.1f} | {y - x:+.1f} |")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("base"); ap.add_argument("cand")
    ap.add_argument("--top", type=int, default=15)
    ap.add_argument("--thread", default="valkey-server")
    a = ap.parse_args()
    bs, bi, bt = load(a.base, a.thread)
    cs, ci, ct = load(a.cand, a.thread)
    print(f"main-thread samples: base {bt}, cand {ct}")
    table("Self", bs, bt, cs, ct, a.top)
    table("Inclusive (frames under call(); [x] = top-level buckets)", bi, bt, ci, ct, a.top)


if __name__ == "__main__":
    main()
