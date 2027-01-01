#!/usr/bin/env python3
"""Bad-bin share and stalls of one two-flow ns-3 run folder.

Usage: score_run.py RUN_DIR [RUN_DIR ...]
Prints: RUN_DIR bad_pct stalls (or RUN_DIR incomplete)

Same computation as linux-lab/compare/fidelity_data.py score() for ns-3 runs
(verify_data.ns3_bins and bad_bins), copied here so this folder does not need
linux-lab: 0.1 s goodput bins from cumulative acked_bytes at the sender,
window 15.0-45.0 s (bins 151-450); a bad bin is one where a flow gets less
than half its own median over the window; a stall is 3 or more bad bins in a
row. A run counts only if it has a `done` file and its CSV reaches 56 s.
"""
import csv
import gzip
import os
import statistics
import sys

WINDOW = (151, 450)


def complete(d):
    if not os.path.exists(os.path.join(d, "done")):
        return False
    with gzip.open(os.path.join(d, "run.csv.gz"), "rt") as fh:
        last = None
        for last in fh:
            pass
    return last is not None and float(last.split(",")[0]) > 56


def ns3_bins(d):
    out = {}
    prev = {}
    with gzip.open(os.path.join(d, "run.csv.gz"), "rt") as fh:
        for r in csv.DictReader(fh):
            if None in r.values():
                continue
            f = int(r["flow_id"])
            k = int(round(float(r["sample_time"]) * 10))
            ack = r.get("acked_bytes")
            rx = int(ack) if ack not in (None, "") else int(r["rx_bytes"])
            out.setdefault(f, {})[k] = (rx - prev.get(f, 0)) * 8 / 0.1 / 1e6
            prev[f] = rx
    return out


def bad_bins(bins, lo, hi):
    bad = 0
    total = 0
    stalls = 0
    for f in (0, 1):
        b = bins.get(f, {})
        u = [b.get(k, 0.0) for k in range(lo, hi + 1)]
        med = statistics.median(u)
        run = 0
        for x in u:
            total += 1
            if x < 0.5 * med:
                bad += 1
                run += 1
                if run == 3:
                    stalls += 1
            else:
                run = 0
    return (bad / total if total else 0), stalls


def score(d):
    """(bad-bin %, stalls), or None if the run did not finish."""
    if not complete(d):
        return None
    share, stalls = bad_bins(ns3_bins(d), *WINDOW)
    return 100 * share, stalls


if __name__ == "__main__":
    for d in sys.argv[1:]:
        s = score(d)
        print(d, "incomplete" if s is None else f"{round(s[0], 2)} {s[1]}")
