#!/usr/bin/env python3
"""Step 3 port comparison before and after the TcpRateLinux ack_elapsed fix.

Usage: ratefix_fidelity.py OUTSUB VARIANT [VARIANT ...]

Same scorer as ports_fidelity.py (linux-lab/compare/fidelity_data.py,
unchanged): only configs that every listed run completed are scored. Writes
fidelity_scores.csv, fidelity_percfg.csv and by_rtt.txt to OUTSUB/ next to
this script, and prints the runs that did not finish for each variant.

Variants ("before" = stored step-3 runs on stock 7db999bf9 TcpRateLinux,
"after" = reruns with piot.diff applied):
  bbr_before     ns3out_cleanp_s1, ns3out_clean_s2, ns3out_clean_s3
  bbr_after      ns3out_rf_bbr_s1-3
  aruuni_before  ns3out_aruuni_s1-3
  aruuni_after   ns3out_rf_aruuni_s1-3
  piot_before    ns3out_piotv3_s1-3 (BBRVariant = BBR V3)
  piot_after     ns3out_rf_piot_s1-3 (BBRVariant = BBR V3)
"""
import collections
import csv
import os
import statistics as st
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
COMPARE = os.path.join(HERE, "..", "..", "..", "linux-lab", "compare")
sys.path.insert(0, COMPARE)
import fidelity_data as fd  # noqa: E402

ALL = {
    "bbr_before": ("This work, stock TcpRateLinux",
                   ["ns3out_cleanp_s1", "ns3out_clean_s2", "ns3out_clean_s3"]),
    "bbr_after": ("This work, ack_elapsed fix", [f"ns3out_rf_bbr_s{s}" for s in (1, 2, 3)]),
    "aruuni_before": ("Aruuni, stock TcpRateLinux", [f"ns3out_aruuni_s{s}" for s in (1, 2, 3)]),
    "aruuni_after": ("Aruuni, ack_elapsed fix", [f"ns3out_rf_aruuni_s{s}" for s in (1, 2, 3)]),
    "piot_before": ("Piotrowska (BBR V3), stock TcpRateLinux", [f"ns3out_piotv3_s{s}" for s in (1, 2, 3)]),
    "piot_after": ("Piotrowska (BBR V3), ack_elapsed fix", [f"ns3out_rf_piot_s{s}" for s in (1, 2, 3)]),
}


def unfinished(folders):
    """Grid configs (pedro_v3_*) a folder has not completed."""
    kernel = next(k for k in fd.KERNEL if os.path.isdir(os.path.join(fd.RES, k)))
    cfgs = sorted(c for c in os.listdir(os.path.join(fd.RES, kernel)) if c.startswith("pedro_v3"))
    out = []
    for f in folders:
        for c in cfgs:
            if fd.score(f, c) is None:
                out.append(f"{f}/{c}")
    return out


def main():
    outsub, ids = sys.argv[1], sys.argv[2:]
    fd.VARIANTS = [(i, ALL[i][0], ALL[i][1]) for i in ids]
    fd.OUT = os.path.join(HERE, outsub)
    os.makedirs(fd.OUT, exist_ok=True)
    fd.main()
    rows = list(csv.DictReader(open(os.path.join(fd.OUT, "fidelity_percfg.csv"))))
    bad = collections.defaultdict(lambda: collections.defaultdict(list))
    cfg = collections.defaultdict(lambda: collections.defaultdict(list))
    for r in rows:
        rtt = r["config"].split("/")[1]
        bad[r["variant"]][rtt].append(float(r["bad_pct"]))
        cfg[r["variant"]][r["config"]].append(float(r["bad_pct"]))
    lines = ["variant | mean bad-bin % at 5/25/100 ms | mean |distance| pp at 5/25/100 ms | configs >3 pp off at 5/25/100 ms"]
    for v in bad:
        line = f"{v:14} | " + " ".join(f"{st.mean(bad[v][k]):5.1f}" for k in ("5", "25", "100"))
        if v != "kernel":
            dist = collections.defaultdict(list)
            for c, x in cfg[v].items():
                dist[c.split("/")[1]].append(abs(st.mean(x) - st.mean(cfg["kernel"][c])))
            line += " | " + " ".join(f"{st.mean(dist[k]):5.2f}" for k in ("5", "25", "100"))
            line += " | " + " ".join(str(sum(1 for y in dist[k] if y > 3)) for k in ("5", "25", "100"))
        lines.append(line)
    lines.append("")
    lines.append("Runs that did not finish (no done file or CSV shorter than 56 s):")
    for i in ids:
        u = unfinished(ALL[i][1])
        lines.append(f"{i}: {len(u)}" + ("" if not u else " -- " + ", ".join(u)))
    text = "\n".join(lines) + "\n"
    open(os.path.join(fd.OUT, "by_rtt.txt"), "w").write(text)
    print(text)


if __name__ == "__main__":
    main()
