#!/usr/bin/env python3
"""Random-loss sweep, before vs after the ack_elapsed fix.

Usage: ratefix_loss.py AFTER_ROOT [OUT_FILE]

AFTER_ROOT holds loss_bbr/, loss_aruuni/ and loss_piot/ as written by
ratefix.sh. The before runs and the Linux runs are the stored step-4 ones.
Utilization is computed by step4-standard-experiments/analyze_step4.py
(measure()). A run counts as unfinished when it has no done file, no
run.csv.gz, its CSV ends before 29.5 s, or its log shows a crash.
"""
import gzip
import os
import re
import statistics
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
S4 = os.path.join(HERE, "..", "..", "step4-standard-experiments")
sys.path.insert(0, S4)
import analyze_step4 as a4  # noqa: E402

LOSSES = ["0", "0.01", "0.1", "0.5", "1", "2", "3", "5", "10"]
CRASH = re.compile(r"exception|abort|assert|core dumped", re.I)


def model_roots(after):
    return [
        ("This work", "bbr", "loss_v3", os.path.join(S4, "runs", "step4"),
         os.path.join(after, "loss_bbr")),
        ("Aruuni", "aruuni", "loss_aruuni", os.path.join(S4, "ports-loss", "px"),
         os.path.join(after, "loss_aruuni")),
        ("Piotrowska (BBR V3)", "piot", "loss_piot",
         os.path.join(S4, "ports-loss-piotv3", "pv3loss"),
         os.path.join(after, "loss_piot")),
    ]


def last_time(path):
    last = None
    with gzip.open(path, "rt") as fh:
        for line in fh:
            last = line
    try:
        return float(last.split(",")[0])
    except (AttributeError, ValueError):
        return 0.0


def collect(root, prefix):
    """Return {loss: [util...]} and the list of unfinished run dirs."""
    util = {l: [] for l in LOSSES}
    bad = []
    for s in (1, 2, 3):
        for l in LOSSES:
            d = os.path.join(root, f"step4-loss_s{s}", f"{prefix}_l{l}")
            csv = os.path.join(d, "run.csv.gz")
            log = os.path.join(d, "log.txt")
            crashed = os.path.exists(log) and CRASH.search(open(log, errors="replace").read())
            if (not os.path.exists(os.path.join(d, "done")) or not os.path.exists(csv)
                    or crashed or last_time(csv) < 29.5):
                bad.append(os.path.relpath(d, root))
                continue
            util[l].append(a4.measure(d)["util"])
    return util, bad


def linux_util():
    """Linux utilization from the stored summary table (ports-loss/summary.txt)."""
    with open(os.path.join(S4, "ports-loss", "summary.txt")) as fh:
        for line in fh:
            if line.startswith("Linux BBRv3"):
                cells = line.strip().split(" | ")[1:]
                return [float(c.split()[0]) for c in cells]
    raise SystemExit("Linux row not found")


def fmt(v):
    if not v:
        return "n/a"
    return f"{statistics.mean(v):.3f} ({min(v):.2f}-{max(v):.2f})"


def main():
    after = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else None
    lnx = linux_util()
    lines = ["Random loss, 100 Mbps/25 ms/1 BDP, 1 flow, 30 s: utilization, "
             "mean (min-max) over finished seeds",
             "loss % | " + " | ".join(LOSSES),
             "Linux BBRv3 | " + " | ".join(f"{x:.3f}" for x in lnx)]
    dist_lines = ["", "Mean |utilization - Linux| over the 9 loss rates "
                  "(0-1 scale); and over loss >= 1 %"]
    bad_lines = ["", "Unfinished loss runs (of 27 per row):"]
    for label, _, prefix, before, aft in model_roots(after):
        for tag, root in (("stock TcpRateLinux", before), ("ack_elapsed fix", aft)):
            util, bad = collect(root, prefix)
            name = f"{label}, {tag}"
            lines.append(name + " | " + " | ".join(fmt(util[l]) for l in LOSSES))
            d = [abs(statistics.mean(util[l]) - lnx[i]) for i, l in enumerate(LOSSES) if util[l]]
            dh = [abs(statistics.mean(util[l]) - lnx[i]) for i, l in enumerate(LOSSES)
                  if util[l] and float(l) >= 1]
            dist_lines.append(f"{name}: {statistics.mean(d):.3f}; {statistics.mean(dh):.3f}")
            bad_lines.append(f"{name}: {len(bad)}" + (" -- " + ", ".join(bad) if bad else ""))
    text = "\n".join(lines + dist_lines + bad_lines) + "\n"
    print(text, end="")
    if out:
        with open(out, "w") as fh:
            fh.write(text)


if __name__ == "__main__":
    main()
