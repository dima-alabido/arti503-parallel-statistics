"""Make the speed-up, efficiency and scalability charts from the speed-up CSV files.

Usage:
    python scripts/plot_results.py                       # every results/raw/speedup_results*.csv
    python scripts/plot_results.py file1.csv file2.csv   # chosen files
If results/raw/ has no speed-up file, the Assignment 2 file (results/assignment2/) is used.

Needs:  pip install matplotlib
Output (results/figures/):
    speedup_<machine>.png      speed-up of every version, largest N, one machine
    efficiency_<machine>.png   efficiency of every version, largest N, one machine
    scalability_<machine>.png  speed-up of the final version for every input size (if the file has 2+ sizes)
    speedup_machines.png       speed-up of the final version on every machine (if 2+ files are given)
The machine name comes from the file name: speedup_results_intel_i7.csv -> intel_i7.
"""
import csv
import glob
import os
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "results", "figures")
FINAL = "Reduction"                       # version used for the machine and input-size comparisons

# fixed colour + marker per version (identity never depends on colour alone)
STYLE = {
    "Lock - per thread":     ("#257de0", "o"),
    "Critical - per thread": ("#f47230", "s"),
    "Atomic - per thread":   ("#00b894", "^"),
    "Reduction":             ("#f2a600", "D"),
}
MACHINE_COLOURS = ["#257de0", "#f47230", "#00b894", "#f2a600", "#ee7fac", "#008a17"]
MACHINE_MARKERS = ["o", "s", "^", "D", "v", "P"]
SIZE_COLOURS = ["#84b9f3", "#338ced", "#1757ac", "#0e3d7e"]      # light -> dark = small -> large N
SIZE_MARKERS = ["o", "s", "^", "D"]
INK, MUTED, GRID, IDEAL = "#1B1F2A", "#5A6478", "#E3E7EF", "#9AA3B5"


def machine_name(path):
    stem = os.path.splitext(os.path.basename(path))[0]
    if stem.startswith("speedup_results_"):
        return stem[len("speedup_results_"):]
    return os.path.basename(os.path.dirname(path))      # e.g. "assignment2" or "raw"


def load(path):
    """{(version, N): [(threads, speedup, efficiency), ...]} for the per-thread versions."""
    data = {}
    with open(path, newline="") as f:
        for r in csv.DictReader(f):
            if r["version"] not in STYLE:
                continue
            key = (r["version"], int(r["N"]))
            data.setdefault(key, []).append((int(r["threads"]), float(r["speedup"]), float(r["efficiency_pct"])))
    for pts in data.values():
        pts.sort()
    return data


def new_axes(title, ylabel):
    fig, ax = plt.subplots(figsize=(7, 4.2), dpi=200)
    ax.set_title(title, color=INK, loc="left")
    ax.set_xlabel("Threads", color=MUTED)
    ax.set_ylabel(ylabel, color=MUTED)
    ax.grid(axis="y", color=GRID, lw=0.8)
    ax.set_axisbelow(True)
    for s in ("top", "right", "left"):
        ax.spines[s].set_visible(False)
    ax.tick_params(colors=MUTED, length=0)
    return fig, ax


def finish(fig, ax, threads, name, ideal=True):
    if ideal:
        ax.plot(threads, threads, color=IDEAL, lw=1.5, ls=(0, (5, 4)), label="Ideal", zorder=1)
    ax.set_xticks(threads)
    ax.legend(frameon=False, labelcolor=INK)
    fig.tight_layout()
    fig.savefig(os.path.join(OUT, name))
    plt.close(fig)
    print("Saved:", os.path.join("results", "figures", name))


def sizes_of(data):
    return sorted({n for (_, n) in data})


def main():
    files = sys.argv[1:] or sorted(glob.glob(os.path.join(ROOT, "results", "raw", "speedup_results*.csv")))
    if not files:
        files = [os.path.join(ROOT, "results", "assignment2", "speedup_results.csv")]
    os.makedirs(OUT, exist_ok=True)

    all_data = {}
    for path in files:
        name, data = machine_name(path), load(path)
        if not data:
            print("Skipped (no speed-up rows):", path)
            continue
        all_data[name] = data
        N = sizes_of(data)[-1]

        # 1. speed-up and 2. efficiency of every version, largest N
        for metric, idx, ylabel in (("speedup", 1, "Speed-up (T_seq / T_p)"), ("efficiency", 2, "Efficiency (%)")):
            fig, ax = new_axes(f"{metric.capitalize()} – {name}, N = {N:,}", ylabel)
            threads = []
            for version, (c, m) in STYLE.items():
                pts = data.get((version, N))
                if not pts:
                    continue
                threads = [p[0] for p in pts]
                ax.plot(threads, [p[idx] for p in pts], color=c, marker=m, ms=6, lw=2, label=version)
            if metric == "efficiency":
                ax.axhline(100, color=IDEAL, lw=1.2, ls=(0, (5, 4)))
                ax.set_ylim(0, 115)
            finish(fig, ax, threads, f"{metric}_{name}.png", ideal=(metric == "speedup"))

        # 3. scalability across input sizes (final version)
        sizes = [n for n in sizes_of(data) if (FINAL, n) in data]
        if len(sizes) >= 2:
            fig, ax = new_axes(f"Speed-up for each input size – {FINAL}, {name}", "Speed-up (T_seq / T_p)")
            for k, n in enumerate(sizes[-len(SIZE_COLOURS):]):
                pts = data[(FINAL, n)]
                threads = [p[0] for p in pts]
                ax.plot(threads, [p[1] for p in pts], color=SIZE_COLOURS[k], marker=SIZE_MARKERS[k],
                        ms=6, lw=2, label=f"N = {n:,}")
            finish(fig, ax, threads, f"scalability_{name}.png")

    # 4. comparison of machines (final version, largest size common to all machines)
    if len(all_data) >= 2:
        common = set.intersection(*[{n for (v, n) in d if v == FINAL} for d in all_data.values()])
        if common:
            N = max(common)
            fig, ax = new_axes(f"Speed-up on each machine – {FINAL}, N = {N:,}", "Speed-up (T_seq / T_p)")
            for k, (name, data) in enumerate(list(all_data.items())[:len(MACHINE_COLOURS)]):
                pts = data[(FINAL, N)]
                threads = [p[0] for p in pts]
                ax.plot(threads, [p[1] for p in pts], color=MACHINE_COLOURS[k], marker=MACHINE_MARKERS[k],
                        ms=6, lw=2, label=name)
            finish(fig, ax, threads, "speedup_machines.png")
        else:
            print("No input size is common to all machines; speedup_machines.png not made.")


if __name__ == "__main__":
    main()
