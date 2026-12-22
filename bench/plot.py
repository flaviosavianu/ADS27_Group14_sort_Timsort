"""Draws the report figures from bench/results/results.csv (needs matplotlib)."""
import csv
import math
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

HERE = Path(__file__).parent
rows = list(csv.DictReader(open(HERE / "results" / "results.csv")))
LABELS = {"timsort": "our Timsort", "std_stable_sort": "std::stable_sort", "std_sort": "std::sort"}


def series(alg, kind, field):
    pts = sorted((int(r["n"]), float(r[field])) for r in rows if r["algorithm"] == alg and r["input"] == kind
           and int(r["n"]) & (int(r["n"]) - 1) == 0)
    return [p[0] for p in pts], [p[1] for p in pts]


def figure(name, field, ylabel, norm):
    kinds = ["random", "runs1000", "replace1pct", "ascending"]
    fig, axes = plt.subplots(2, 2, figsize=(10, 7))
    for ax, kind in zip(axes.flat, kinds):
        for (alg, label), style in zip(LABELS.items(), ["o-", "s--", "^:"]):
            x, y = series(alg, kind, field)
            ax.plot(x, [norm(v, n) for n, v in zip(x, y)], style, label=label)
        ax.set_xscale("log", base=2)
        ax.set_title(kind)
        ax.set_xlabel("n")
        ax.set_ylabel(ylabel)
        ax.set_ylim(bottom=0)
    axes.flat[0].legend()
    fig.tight_layout()
    fig.savefig(HERE / "figures" / name, dpi=150)


figure("time.png", "time_us", "ns / (n log2 n)", lambda us, n: us * 1000 / (n * math.log2(n)))
figure("comparisons.png", "comparisons", "comparisons / (n log2 n)", lambda c, n: c / (n * math.log2(n)))
