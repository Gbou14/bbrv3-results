#!/usr/bin/env python3
"""Per loss round of kernel BBRv3 Startup (per-ACK bbrack.bt trace):
packets newly marked lost (tp->lost increase), loss events counted
(ACKs with rs->losses > 0, as bbr_check_loss_too_high_in_startup does),
and the rate sample at the round start that the exit check uses.
Times +25 ms (handshake) to match ns-3's clock.
Usage: kernel_ack_startup.py <bbr.csv.gz> ...
"""
import gzip, sys

for f in sys.argv[1:]:
    rows = []
    with gzip.open(f, "rt") as fh:
        for line in fh:
            p = line.strip().split(",")
            if len(p) == 16 and p[1] == "ACK" and p[2] == "0":
                rows.append(p)
    t0 = int(rows[0][0])
    print(f"== {f.split('/')[-3]}")
    lost0 = int(rows[0][13]); ev = 0; start = None; marked0 = lost0
    for i, p in enumerate(rows):
        t = (int(p[0]) - t0) / 1e9 + 0.025
        mode = p[5]
        # loss_round_start of THIS ack is visible in the next row (state left by previous ACK)
        nxt = rows[i + 1] if i + 1 < len(rows) else None
        if int(p[9]) > 0:
            ev += 1
        if nxt and nxt[8] == "1":
            tp_lost = int(nxt[13])
            print(f"  round end {t:.4f}  ca={p[3]} out={p[4]:>4s}  marked_lost={tp_lost - marked0:3d}  events={ev:2d}  "
                  f"rs_lost={p[10]:>3s} rs_tx_in_flight={p[11]:>4s} ({100*int(p[10])/max(1,int(p[11])):.1f}%)  "
                  f"kernel_counter_after={nxt[7]}  mode_after={nxt[5]}")
            marked0 = tp_lost; ev = 0
        if mode != "0":
            print(f"  Startup exit at {t:.4f}")
            break
