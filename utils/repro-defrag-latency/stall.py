#!/usr/bin/env python3
"""Periodically SIGSTOP every valkey-server built in TREE, to mimic runner scheduling stalls.

usage: stall.py TREE STALL_MIN_MS STALL_MAX_MS GAP_MIN_MS GAP_MAX_MS

Only processes whose executable is TREE/src/valkey-server are signalled.
"""
import os, random, signal, sys, time

tree, smin, smax, gmin, gmax = sys.argv[1], *map(float, sys.argv[2:6])
exe = os.path.realpath(os.path.join(tree, "src/valkey-server"))

def targets():
    pids = []
    for d in os.listdir("/proc"):
        if d.isdigit():
            try:
                if os.readlink(f"/proc/{d}/exe") == exe:
                    pids.append(int(d))
            except OSError:
                pass
    return pids

pids, last_scan = [], 0.0
while True:
    time.sleep(random.uniform(gmin, gmax) / 1000)
    now = time.monotonic()
    if now - last_scan > 0.5:
        pids, last_scan = targets(), now
    stall = random.uniform(smin, smax) / 1000
    stopped = []
    for p in pids:
        try:
            os.kill(p, signal.SIGSTOP)
            stopped.append(p)
        except ProcessLookupError:
            pass
    end = time.monotonic() + stall
    while time.monotonic() < end:
        pass
    for p in stopped:
        try:
            os.kill(p, signal.SIGCONT)
        except ProcessLookupError:
            pass
