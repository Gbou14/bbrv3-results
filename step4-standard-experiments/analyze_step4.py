#!/usr/bin/env python3
"""Step 4 tables: throughput share, Jain index, utilization, loss, queue delay.

Usage: analyze_step4.py <results root> [out dir]

<results root> holds <matrix>_s<seed>/<config>/ run folders (params.txt,
run.csv.gz, log.txt) from run_step4_matrix.sh. Each run is measured over
[last join + 5 s, end]; seeds are averaged per config.

Writes step4_runs.csv (one row per run) and step4_summary.csv (mean and
standard deviation over seeds per config).
"""

import collections
import csv
import gzip
import os
import re
import statistics
import sys


def params(d):
    p = {}
    for tok in open(os.path.join(d, "params.txt")).read().split():
        if "=" in tok:
            k, v = tok.split("=", 1)
            p[k] = v
    return p


def flow_algos(cc):
    """'bbr:1,cubic:2' -> ['bbr', 'cubic', 'cubic'] in flow order."""
    out = []
    for part in cc.split(","):
        name, n = part.split(":")
        out += [name] * int(n)
    return out


def measure(d):
    p = params(d)
    algos = flow_algos(p["cc"])
    n = len(algos)
    bw = float(p["bw"]) * 1e6
    interval = float(p.get("interval", 0))
    dur = float(p["dur"])
    lo = (n - 1) * interval + 5.0
    hi = dur
    acked = collections.defaultdict(dict)
    wait = []
    with gzip.open(os.path.join(d, "run.csv.gz"), "rt") as fh:
        for r in csv.DictReader(fh):
            if None in r.values():
                continue
            t = float(r["sample_time"])
            f = int(r["flow_id"])
            a = r.get("acked_bytes") or r["rx_bytes"]
            acked[f][round(t, 3)] = int(a)
            if lo <= t <= hi and r.get("bot_waiting_time") not in (None, ""):
                wait.append(float(r["bot_waiting_time"]))

    def at(f, t):
        ts = [x for x in acked[f] if x <= t + 1e-9]
        return acked[f][max(ts)] if ts else 0

    tput = [(at(f, hi) - at(f, lo)) * 8 / (hi - lo) for f in range(n)]
    total = sum(tput)
    jain = total**2 / (n * sum(x * x for x in tput)) if any(tput) else 0.0
    # FlowMonitor lines: data flows are the odd-numbered flows (1, 3, ...).
    tx = lost = 0
    for line in open(os.path.join(d, "log.txt")):
        m = re.match(r"flow (\d+) .*txPackets=(\d+) .*lostPackets=(\d+)", line)
        if m and int(m.group(1)) % 2 == 1:
            tx += int(m.group(2))
            lost += int(m.group(3))
    by_algo = collections.defaultdict(float)
    for a, x in zip(algos, tput):
        by_algo[a] += x
    return {
        "config": os.path.basename(d),
        "cc": p["cc"],
        "rtt": p["rtt"],
        "buf_bdp": p.get("buf_bdp"),
        "loss_cfg": p.get("loss"),
        "flows": n,
        "window_s": f"{lo:g}-{hi:g}",
        "util": total / bw,
        "jain": jain,
        "flow_mbps": " ".join(f"{x / 1e6:.1f}" for x in tput),
        "share_first_algo": by_algo[algos[0]] / total if total else 0.0,
        "first_flow_share": tput[0] / total if total else 0.0,
        "loss_pct": 100.0 * lost / tx if tx else 0.0,
        "queue_ms": 1e3 * statistics.mean(wait) if wait else 0.0,
    }


def main():
    root = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else "."
    rows = []
    for mdir in sorted(os.listdir(root)):
        m = re.match(r"(step4-\w+)_s(\d+)$", mdir)
        if not m:
            continue
        for cfg in sorted(os.listdir(os.path.join(root, mdir))):
            d = os.path.join(root, mdir, cfg)
            if not os.path.exists(os.path.join(d, "run.csv.gz")):
                continue
            r = measure(d)
            r["matrix"] = m.group(1)
            r["seed"] = int(m.group(2))
            rows.append(r)
    if not rows:
        sys.exit("no runs found under " + root)
    keys = ["matrix", "config", "seed"] + [k for k in rows[0] if k not in ("matrix", "config", "seed")]
    with open(os.path.join(out, "step4_runs.csv"), "w", newline="") as fh:
        w = csv.DictWriter(fh, keys)
        w.writeheader()
        w.writerows(rows)
    num = ["util", "jain", "share_first_algo", "first_flow_share", "loss_pct", "queue_ms"]
    groups = collections.OrderedDict()
    for r in rows:
        groups.setdefault((r["matrix"], r["config"]), []).append(r)
    with open(os.path.join(out, "step4_summary.csv"), "w", newline="") as fh:
        w = csv.writer(fh)
        w.writerow(["matrix", "config", "cc", "rtt", "buf_bdp", "loss_cfg", "seeds"]
                   + [f"{k}_{s}" for k in num for s in ("mean", "sd")])
        for (mat, cfg), rs in groups.items():
            row = [mat, cfg, rs[0]["cc"], rs[0]["rtt"], rs[0]["buf_bdp"], rs[0]["loss_cfg"], len(rs)]
            for k in num:
                v = [r[k] for r in rs]
                row += [f"{statistics.mean(v):.4f}", f"{statistics.stdev(v) if len(v) > 1 else 0:.4f}"]
            w.writerow(row)
    print(f"{len(rows)} runs, {len(groups)} configs -> {out}")


if __name__ == "__main__":
    main()
