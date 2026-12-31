#!/usr/bin/env python3
"""Kernel BBRv3 Startup at 2% loss from the bpftrace csv (bbr.csv.gz).

Per sampled ACK row (at most one per ms): v3_flags bits 27-30 =
loss_events_in_round, bit 21 = loss_round_start (struct bbr word after
prior_rcv_nxt, net/ipv4/tcp_bbr.c v3). Times are shifted by +25 ms (the
handshake RTT) to match ns-3's clock, whose t = 0 is the SYN.
Usage: kernel_startup.py <bbr.csv.gz> ...
"""
import gzip, sys

for f in sys.argv[1:]:
    rows = []
    with gzip.open(f, "rt") as fh:
        for line in fh:
            p = line.strip().split(",")
            if len(p) < 29 or not p[0].isdigit() or p[1] != "0":
                continue
            rows.append(p)
    t0 = int(rows[0][0])
    peaks = []  # (time, max loss_events_in_round) per loss round in Startup
    cur, exit_t = 0, None
    for p in rows:
        t = (int(p[0]) - t0) / 1e9 + 0.025
        flags = int(p[28])
        ev = (flags >> 27) & 15
        lrs = (flags >> 21) & 1
        if p[6] != "0":
            exit_t = t
            break
        if lrs and cur:
            peaks.append((round(t, 3), cur))
            cur = 0
        cur = max(cur, ev)
    print(f"{f.split('/')[-3]:12s} exit {exit_t:.3f} s; loss rounds in Startup (time, max events seen): {peaks}")
