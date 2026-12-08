"""Plot speed-up and efficiency from speedup_results.csv
(results/raw/ if a new run exists, otherwise results/assignment2/).

Usage:  python scripts/plot_results.py [path/to/speedup_results.csv]
Needs:  pip install matplotlib
Output: results/figures/speedup.png and results/figures/efficiency.png
"""
import csv
import os
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if len(sys.argv) > 1:
    CSV_PATH = sys.argv[1]
else:  # newest run first, otherwise the Assignment 2 results
    new = os.path.join(ROOT, "results", "raw", "speedup_results.csv")
    CSV_PATH = new if os.path.exists(new) else os.path.join(ROOT, "results", "assignment2", "speedup_results.csv")
OUT = os.path.join(ROOT, "results", "figures")

# fixed colour + marker per version (identity never depends on colour alone)
STYLE = {
    "Lock - per thread":     ("#257de0", "o"),
    "Critical - per thread": ("#f47230", "s"),
    "Atomic - per thread":   ("#00b894", "^"),
    "Reduction":             ("#f2a600", "D"),
}
INK, MUTED, GRID = "#1B1F2A", "#5A6478", "#E3E7EF"

rows = list(csv.DictReader(open(CSV_PATH, newline="")))
N_main = max(int(r["N"]) for r in rows)
data = {}
for r in rows:
    if int(r["N"]) != N_main or r["version"] not in STYLE:
        continue
    data.setdefault(r["version"], []).append(
        (int(r["threads"]), float(r["speedup"]), float(r["efficiency_pct"])))


def style_axes(ax, xlabel, ylabel):
    ax.set_xlabel(xlabel, color=MUTED)
    ax.set_ylabel(ylabel, color=MUTED)
    ax.grid(axis="y", color=GRID, lw=0.8)
    ax.set_axisbelow(True)
    for s in ("top", "right", "left"):
        ax.spines[s].set_visible(False)
    ax.tick_params(colors=MUTED, length=0)


os.makedirs(OUT, exist_ok=True)
threads = sorted({t for v in data.values() for t, _, _ in v})

# speed-up
fig, ax = plt.subplots(figsize=(7, 4.2), dpi=200)
ax.plot(threads, threads, color="#9AA3B5", lw=1.5, ls=(0, (5, 4)), label="Ideal")
for name, pts in data.items():
    pts.sort()
    c, m = STYLE[name]
    ax.plot([p[0] for p in pts], [p[1] for p in pts], color=c, marker=m, ms=6, lw=2, label=name)
ax.set_xticks(threads)
style_axes(ax, "Threads", "Speed-up (T_seq / T_p)")
ax.set_title(f"Speed-up, N = {N_main:,}", color=INK, loc="left")
ax.legend(frameon=False, labelcolor=INK)
fig.tight_layout()
fig.savefig(os.path.join(OUT, "speedup.png"))

# efficiency
fig, ax = plt.subplots(figsize=(7, 4.2), dpi=200)
for name, pts in data.items():
    c, m = STYLE[name]
    ax.plot([p[0] for p in pts], [p[2] for p in pts], color=c, marker=m, ms=6, lw=2, label=name)
ax.axhline(100, color="#9AA3B5", lw=1.2, ls=(0, (5, 4)))
ax.set_xticks(threads)
ax.set_ylim(0, 110)
style_axes(ax, "Threads", "Efficiency (%)")
ax.set_title(f"Efficiency, N = {N_main:,}", color=INK, loc="left")
ax.legend(frameon=False, labelcolor=INK)
fig.tight_layout()
fig.savefig(os.path.join(OUT, "efficiency.png"))

print("Saved:", os.path.join(OUT, "speedup.png"), "and efficiency.png")
