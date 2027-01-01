#!/usr/bin/env python3
"""Summarize rate-sample-repro logs.

Usage: analyze.py LOG [LOG ...]

For each log: samples BBR could use (delivered >= 0 and interval > 0), how
many exceed the link's payload rate, the largest ratio, how many of those
over-rate samples kept the previous ACK's P (same prior_delivered while
delivered grew, and how many of those also kept ack_elapsed), and BBR's bandwidth estimate over time.
"""

import csv
import sys


def load(path):
    meta = {}
    rows = []
    with open(path) as f:
        lines = [l for l in f if l.strip()]
    for l in lines:
        if l.startswith("#"):
            for tok in l[1:].split():
                if "=" in tok:
                    k, v = tok.split("=", 1)
                    meta[k] = v
    body = [l for l in lines if not l.startswith("#")]
    for r in csv.DictReader(body):
        rows.append({k: float(v) for k, v in r.items()})
    return meta, rows


def summarize(path):
    meta, rows = load(path)
    pay = float(meta["payload_bps"])
    valid = [r for r in rows if r["valid"] == 1]
    over = []
    stale = 0
    stale_ack = 0
    prev = None
    for r in rows:
        if r["valid"] == 1 and r["delivery_rate"] > pay:
            over.append(r)
            if (
                prev is not None
                and r["prior_delivered"] == prev["prior_delivered"]
                and r["delivered"] > prev["delivered"] >= 0
            ):
                stale += 1
                if abs(r["ack_elapsed"] - prev["ack_elapsed"]) < 1e-9:
                    stale_ack += 1
        prev = r
    # Samples whose delivery_rate differs from delivered/interval: BBR was
    # handed a rate left over from an earlier sample.
    mism = sum(1 for r in valid if abs(r["delivery_rate"] - r["calc_rate"]) > 1.0)
    over_calc = sum(1 for r in valid if r["calc_rate"] > pay)
    maxratio = max((r["delivery_rate"] / pay for r in valid), default=0.0)
    maxcalc = max((r["calc_rate"] / pay for r in valid), default=0.0)
    # BBR max-bw filter over time: value at each whole second, and the
    # share of ACKs (after the first second) where it exceeds the link.
    series = []
    nxt = 1.0
    for r in rows:
        while r["t"] >= nxt:
            series.append((nxt, r["bbr_max_bw"] / pay))
            nxt += 1.0
    late = [r for r in rows if r["t"] >= 1.0]
    bw_over = sum(1 for r in late if r["bbr_max_bw"] > pay * 1.0001)
    return {
        "meta": meta,
        "acks": len(rows),
        "valid": len(valid),
        "over": len(over),
        "over_calc": over_calc,
        "maxratio": maxratio,
        "maxcalc": maxcalc,
        "stale": stale,
        "stale_ack": stale_ack,
        "mism": mism,
        "bw_max": max((r["bbr_max_bw"] / pay for r in rows), default=0.0),
        "bw_over_share": bw_over / len(late) if late else 0.0,
        "bw_end": rows[-1]["bbr_max_bw"] / pay if rows else 0.0,
        "series": series,
    }


def main():
    print(
        "log | ACKs | usable samples | > payload rate | max ratio | "
        "over-rate with same P as previous ACK (and same ack_elapsed) | rate != delivered/interval | "
        "BBR max_bw: peak, share of ACKs above link, at end | drops"
    )
    for p in sys.argv[1:]:
        s = summarize(p)
        print(
            f"{p} | {s['acks']} | {s['valid']} | {s['over']} ({s['over_calc']} by "
            f"delivered/interval) | {s['maxratio']:.3f} ({s['maxcalc']:.3f}) | "
            f"{s['stale']} ({s['stale_ack']}) of {s['over']} | {s['mism']} | {s['bw_max']:.3f}, "
            f"{100 * s['bw_over_share']:.1f}%, {s['bw_end']:.3f} | {s['meta'].get('drops')}"
        )
        pts = [f"{t:.0f}s:{v:.2f}" for t, v in s["series"][:: max(1, len(s["series"]) // 12)]]
        print("   BBR max_bw / payload rate over time: " + " ".join(pts))


if __name__ == "__main__":
    main()
