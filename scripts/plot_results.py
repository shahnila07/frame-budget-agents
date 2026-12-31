"""Make figures from the CSV files in results/.

Usage: python scripts/plot_results.py
"""
import csv
from pathlib import Path

import matplotlib.pyplot as plt

ROOT = Path(__file__).resolve().parent.parent
RESULTS = ROOT / "results"
FRAME_MS = 1000 / 60


def read(name):
    with open(RESULTS / name, newline="") as f:
        return list(csv.DictReader(f))


def plot_agents():
    rows = read("all_agents.csv")
    names = [r["agent"] for r in rows]
    score = [float(r["mean_score"]) for r in rows]
    p99 = [float(r["p99_ms"]) for r in rows]
    budget = float(rows[0]["budget_ms"])

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(10, 4))
    std = [float(r["score_std"]) for r in rows]
    ax1.bar(names, score, yerr=std, capsize=3, color="#3b6ea5")
    ax1.set_title("Food eaten per game (higher is better)")
    ax1.set_ylabel("mean score")

    ax2.bar(names, p99, color="#c06030")
    ax2.axhline(budget, ls="--", color="black", label=f"AI budget {budget:g} ms")
    ax2.axhline(FRAME_MS, ls=":", color="red", label="whole frame at 60 FPS")
    ax2.set_yscale("log")
    ax2.set_title("99th percentile decision time")
    ax2.set_ylabel("ms (log scale)")
    ax2.legend()
    fig.tight_layout()
    fig.savefig(RESULTS / "agents.png", dpi=150)


def plot_sweep():
    rows = read("budget_sweep.csv")
    budget = [float(r["budget_ms"]) for r in rows]
    score = [float(r["mean_score"]) for r in rows]
    std = [float(r["score_std"]) for r in rows]

    fig, ax = plt.subplots(figsize=(5.5, 4))
    ax.errorbar(budget, score, yerr=std, marker="o", capsize=3, color="#3b6ea5")
    ax.set_xscale("log")
    ax.set_xlabel("AI time budget per frame (ms, log scale)")
    ax.set_ylabel("mean score")
    ax.set_title("Anytime planner: score against time budget")
    ax.grid(alpha=0.3)
    fig.tight_layout()
    fig.savefig(RESULTS / "budget_sweep.png", dpi=150)


if __name__ == "__main__":
    plot_agents()
    plot_sweep()
    print("saved figures to", RESULTS)
