#!/usr/bin/env python3
"""Step 4 figures: Linux kernel vs ns-3 on the loss, coexistence and buffer
matrices. Reads step4_runs.csv (ns-3), linux/linux_step4_runs.csv (kernel)
and ../step5-core-fixes/loss-sweep/summary.txt. Writes figures/*.png.

Colors: categorical slots 1-3 of the dataviz reference palette, fixed order
(Linux, ns-3, ns-3 + core fixes). ns-3 BBRv3 is this port; BBRv1 and Cubic are the stock ns-3 models. Identity is also carried by marker and
line style and by direct labels, so it never depends on color alone.
"""
import collections
import csv
import os

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "figures")
os.makedirs(OUT, exist_ok=True)

INK, INK2, GRID = "#191919", "#666666", "#e6e6e6"
STYLE = {
    "Linux kernel": dict(color="#257de0", marker="o", ls="-"),
    "ns-3": dict(color="#f47230", marker="s", ls="--"),
    "ns-3 + core fixes": dict(color="#00b894", marker="^", ls=":"),
}
plt.rcParams.update({
    "font.size": 9, "axes.edgecolor": INK2, "axes.labelcolor": INK2,
    "xtick.color": INK2, "ytick.color": INK2, "text.color": INK,
    "axes.spines.top": False, "axes.spines.right": False,
    "axes.grid": True, "grid.color": GRID, "grid.linewidth": 0.8,
    "lines.linewidth": 2, "lines.markersize": 5, "legend.frameon": False,
})


def load(fn):
    d = collections.defaultdict(list)
    for r in csv.DictReader(open(fn)):
        d[(r["matrix"], r["config"])].append(r)
    return d


L = load(os.path.join(HERE, "linux", "linux_step4_runs.csv"))
N = load(os.path.join(HERE, "step4_runs.csv"))


def series(src, matrix, prefix, xkey, ykey):
    pts = []
    for (m, c), rs in src.items():
        if m == matrix and c.startswith(prefix):
            ys = [float(r[ykey]) for r in rs]
            pts.append((float(rs[0][xkey]), sum(ys) / len(ys), min(ys), max(ys)))
    return sorted(pts)


def draw(ax, pts, name, xmap=lambda x: x):
    st = STYLE[name]
    xs = [xmap(p[0]) for p in pts]
    ys = [p[1] for p in pts]
    lo = [max(0.0, p[1] - p[2]) for p in pts]
    hi = [max(0.0, p[3] - p[1]) for p in pts]
    ax.errorbar(xs, ys, yerr=[lo, hi], color=st["color"], marker=st["marker"],
                ls=st["ls"], capsize=2, elinewidth=1, label=name,
                markeredgecolor="white", markeredgewidth=0.8)


# Figure 1: utilization vs random loss. 0% is drawn at 0.003 on the log axis.
ZERO = 0.003
xm = lambda x: x if x > 0 else ZERO  # noqa: E731
core = []
for line in open(os.path.join(HERE, "..", "step5-core-fixes", "loss-sweep", "summary.txt")):
    parts = [p.strip() for p in line.split("|")]
    if len(parts) == 3:
        try:
            x, y = float(parts[0]), float(parts[2])
        except ValueError:
            continue
        core.append((x, y, y, y))

fig, axes = plt.subplots(1, 3, figsize=(9, 3), sharey=True)
for ax, (prefix, title) in zip(axes, [("loss_v3", "BBRv3"), ("loss_v1", "BBRv1"), ("loss_cubic", "Cubic")]):
    draw(ax, series(L, "step4-loss", prefix, "loss_cfg", "util"), "Linux kernel", xm)
    draw(ax, series(N, "step4-loss", prefix, "loss_cfg", "util"), "ns-3", xm)
    # Core-fix line held back until the corrected step-5 rerun is scored
    # (the first patch double counted losses).
    if prefix == "loss_v3" and os.environ.get("PLOT_CORE") == "1":
        draw(ax, core, "ns-3 + core fixes", xm)
    ax.set_xscale("log")
    ax.set_xticks([ZERO, 0.01, 0.1, 1, 10])
    ax.set_xticklabels(["0", "0.01", "0.1", "1", "10"])
    ax.set_title(title, loc="left", fontsize=10, color=INK)
    ax.set_xlabel("random loss (%)")
    ax.set_ylim(0, 1.02)
axes[0].set_ylabel("link utilization")
axes[0].legend(loc="lower left", fontsize=8)
fig.suptitle("Utilization under random loss, 100 Mbps / 25 ms / 1 BDP (mean, bars = min-max of 3 seeds)",
             x=0.01, ha="left", fontsize=10, color=INK)
fig.tight_layout()
fig.savefig(os.path.join(OUT, "loss_utilization.png"), dpi=200)

# Figure 2: BBR share of the link against one Cubic flow vs buffer size.
fig, axes = plt.subplots(1, 2, figsize=(7, 3), sharey=True)
for ax, (prefix, title) in zip(axes, [("coex_v3", "BBRv3 vs Cubic"), ("coex_v1", "BBRv1 vs Cubic")]):
    draw(ax, series(L, "step4-coex", prefix, "buf_bdp", "share_first_algo"), "Linux kernel")
    draw(ax, series(N, "step4-coex", prefix, "buf_bdp", "share_first_algo"), "ns-3")
    ax.axhline(0.5, color=INK2, lw=1, ls="-", zorder=0)
    ax.text(16, 0.52, "fair share", ha="right", va="bottom", fontsize=8, color=INK2)
    ax.set_xscale("log", base=2)
    ax.set_xticks([0.5, 1, 2, 4, 8, 16])
    ax.set_xticklabels(["0.5", "1", "2", "4", "8", "16"])
    ax.set_title(title, loc="left", fontsize=10, color=INK)
    ax.set_xlabel("buffer (BDP)")
    ax.set_ylim(0, 1)
axes[0].set_ylabel("BBR share of throughput")
axes[0].legend(loc="lower left", fontsize=8)
fig.tight_layout()
fig.savefig(os.path.join(OUT, "coexistence_share.png"), dpi=200)

# Figure 3: loss rate vs buffer size, 2 flows of the same algorithm.
fig, axes = plt.subplots(1, 2, figsize=(7, 3))
for ax, (prefix, title) in zip(axes, [("buf_v3", "BBRv3"), ("buf_v1", "BBRv1")]):
    draw(ax, series(L, "step4-buffer", prefix, "buf_bdp", "loss_pct"), "Linux kernel")
    draw(ax, series(N, "step4-buffer", prefix, "buf_bdp", "loss_pct"), "ns-3")
    ax.set_xscale("log", base=2)
    ax.set_xticks([0.1, 0.25, 0.5, 1, 2, 4, 8, 16])
    ax.set_xticklabels(["0.1", "0.25", "0.5", "1", "2", "4", "8", "16"])
    ax.set_title(title, loc="left", fontsize=10, color=INK)
    ax.set_xlabel("buffer (BDP)")
    ax.set_ylim(bottom=0)
axes[0].set_ylabel("loss / retransmission (%)")
axes[0].legend(loc="upper right", fontsize=8)
fig.tight_layout()
fig.savefig(os.path.join(OUT, "buffer_loss.png"), dpi=200)
print("wrote", sorted(os.listdir(OUT)))
