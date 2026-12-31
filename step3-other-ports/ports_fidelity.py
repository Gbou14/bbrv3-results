#!/usr/bin/env python3
"""Step 3: score the three ns-3 BBRv3 ports against the Linux kernel grid.

Same scorer as step 2 (linux-lab/compare/fidelity_data.py, unchanged). All
three ports ran on the same stock ns-3 tree and harness. Only seeds whose
folder is complete (36 runs) are used. Writes fidelity_scores.csv,
fidelity_percfg.csv and by_rtt.txt next to this script.
"""
import collections
import csv
import glob
import os
import statistics as st
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
COMPARE = os.path.join(HERE, "..", "..", "linux-lab", "compare")
RESULTS = os.path.join(HERE, "..", "..", "linux-lab", "results")
sys.path.insert(0, COMPARE)
import fidelity_data as fd  # noqa: E402


def seeds(prefix):
    out = []
    for s in (1, 2, 3):
        d = f"ns3out_{prefix}_s{s}"
        if len(glob.glob(os.path.join(RESULTS, d, "*", "run.csv.gz"))) == 36:
            out.append(d)
    return out


fd.VARIANTS = [v for v in [
    ("clean_ietf", "This work (TcpBbrV3, draft-07)", seeds("clean")),
    ("aruuni", "Aruuni (TcpBbr3)", seeds("aruuni")),
    ("piot", "Piotrowska (TcpBbrPiot, default BBRv1 mode; invalid as BBRv3)", seeds("piot")),
    ("piotv3", "Piotrowska (TcpBbrPiot, BBRVariant=BBR V3)", seeds("piotv3")),
] if v[2]]
# PORTS=clean,piot restricts the comparison (the scorer keeps only configs every
# listed run completed, so leaving out a crashing port widens the config set).
if os.environ.get("PORTS"):
    keep = os.environ["PORTS"].split(",")
    fd.VARIANTS = [v for v in fd.VARIANTS if v[0].split("_")[0] in keep]
OUTSUB = os.environ.get("OUTSUB", "")
fd.OUT = os.path.join(HERE, OUTSUB)
os.makedirs(fd.OUT, exist_ok=True)

if __name__ == "__main__":
    for v in fd.VARIANTS:
        print(v[0], "seeds:", len(v[2]))
    fd.main()
    rows = list(csv.DictReader(open(os.path.join(fd.OUT, "fidelity_percfg.csv"))))
    bad = collections.defaultdict(lambda: collections.defaultdict(list))
    cfg = collections.defaultdict(lambda: collections.defaultdict(list))
    for r in rows:
        rtt = r["config"].split("/")[1]
        bad[r["variant"]][rtt].append(float(r["bad_pct"]))
        cfg[r["variant"]][r["config"]].append(float(r["bad_pct"]))
    with open(os.path.join(fd.OUT, "by_rtt.txt"), "w") as fh:
        fh.write("variant | mean bad-bin % at 5/25/100 ms | mean |distance| pp at 5/25/100 ms | configs >3 pp off at 5/25/100 ms\n")
        for v in bad:
            line = f"{v:11} | " + " ".join(f"{st.mean(bad[v][k]):5.1f}" for k in ("5", "25", "100"))
            if v != "kernel":
                dist = collections.defaultdict(list)
                for c, x in cfg[v].items():
                    if c in cfg["kernel"]:
                        dist[c.split("/")[1]].append(abs(st.mean(x) - st.mean(cfg["kernel"][c])))
                line += " | " + " ".join(f"{st.mean(dist[k]):5.2f}" for k in ("5", "25", "100"))
                line += " | " + " ".join(str(sum(1 for y in dist[k] if y > 3)) for k in ("5", "25", "100"))
            fh.write(line + "\n")
    print(open(os.path.join(fd.OUT, "by_rtt.txt")).read())
