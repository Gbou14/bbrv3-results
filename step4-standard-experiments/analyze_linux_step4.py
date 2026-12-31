#!/usr/bin/env python3
"""Step 4 tables for the Linux kernel runs (nsperf, gavin-bbrv3-a).

Usage: analyze_linux_step4.py <results root> [out dir]

<results root> holds step4-<matrix>_s<repeat>/<config>/ folders from
run_matrix.sh (params.txt, flows.csv, summary.json). The metrics follow
analyze_step4.py so the two tables can be compared row by row:

- window: [last join + 5 s, end], as in ns-3;
- throughput per flow: mean of the 0.1 s goodput_mbps bins in the window
  (goodput, like ns-3 acked bytes); util = sum / link rate;
- jain, share_first_algo, first_flow_share: as in ns-3;
- loss_pct: sender TcpRetransSegs / TcpOutSegs over the whole run (ns-3
  uses FlowMonitor lost / tx packets over the whole run);
- queue_ms: mean over flows and window bins of rtt_ms_p50 - base RTT
  (ns-3 uses the bottleneck queue sojourn time).

Repeats stand in for seeds (nsperf has no RngRun). Writes
linux_step4_runs.csv and linux_step4_summary.csv.
"""

import collections
import csv
import json
import os
import re
import statistics
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from analyze_step4 import flow_algos, params  # noqa: E402


def measure(d):
    p = params(d)
    algos = flow_algos(p["cc"])
    n = len(algos)
    bw = float(p["bw"]) * 1e6
    base = float(p["rtt"])
    lo = (n - 1) * float(p.get("interval", 0)) + 5.0
    hi = float(p["dur"])
    good = collections.defaultdict(list)
    qd = []
    with open(os.path.join(d, "flows.csv")) as fh:
        for r in csv.DictReader(fh):
            t = float(r["t"])
            if lo < t <= hi + 1e-9:
                good[int(r["flow"])].append(float(r["goodput_mbps"]) * 1e6)
                if r["rtt_ms_p50"] not in ("", "nan"):
                    qd.append(max(0.0, float(r["rtt_ms_p50"]) - base))
    nbins = round((hi - lo) / 0.1)
    # A flow with no packets in a bin has no row: count it as zero.
    tput = [sum(good[f]) / nbins if nbins else 0.0 for f in range(n)]
    total = sum(tput)
    jain = total**2 / (n * sum(x * x for x in tput)) if any(tput) else 0.0
    s = json.load(open(os.path.join(d, "summary.json")))
    ns = s.get("sender_nstat", {})
    out_segs = ns.get("TcpOutSegs", 0)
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
        "loss_pct": 100.0 * ns.get("TcpRetransSegs", 0) / out_segs if out_segs else 0.0,
        "queue_ms": statistics.mean(qd) if qd else 0.0,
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
            if not os.path.exists(os.path.join(d, "done")):
                print("skip (no done marker):", d)
                continue
            r = measure(d)
            r["matrix"] = m.group(1)
            r["seed"] = int(m.group(2))
            rows.append(r)
    if not rows:
        sys.exit("no runs found under " + root)
    keys = ["matrix", "config", "seed"] + [k for k in rows[0] if k not in ("matrix", "config", "seed")]
    with open(os.path.join(out, "linux_step4_runs.csv"), "w", newline="") as fh:
        w = csv.DictWriter(fh, keys)
        w.writeheader()
        w.writerows(rows)
    num = ["util", "jain", "share_first_algo", "first_flow_share", "loss_pct", "queue_ms"]
    groups = collections.OrderedDict()
    for r in rows:
        groups.setdefault((r["matrix"], r["config"]), []).append(r)
    with open(os.path.join(out, "linux_step4_summary.csv"), "w", newline="") as fh:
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
