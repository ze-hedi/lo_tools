"""Plot bench results (one PNG per LP): iterations, solve time and correctness per solver.

Usage: python plot_results.py [results_dir]   (reads lp*.txt written by ~/code/pdlp/bench)
"""

import sys
from pathlib import Path

import matplotlib.pyplot as plt

REL_TOL = 1e-4  # objective rel. diff vs reference (first solver) to count as "right"
COLORS = {"XPRESS": "#2a6fdb", "HIGHS": "#1b9e77", "PDLP": "#d95f02", "PDLP_GPU": "#7570b3", "POPSO": "#e7298a", "SIRIUS": "#66a61e"}


def parse(path: Path) -> list[dict]:
    rows = []
    for line in path.read_text().splitlines():
        parts = line.split()
        if len(parts) == 9 and parts[0] != "solver":
            rows.append(
                {
                    "solver": parts[0],
                    "status": parts[1],
                    "time": float(parts[3]),
                    "objective": float(parts[4]),
                    "rel_diff": float(parts[5]),
                    "iters": int(parts[6]),
                }
            )
    return rows


def is_right(r: dict) -> bool:
    return r["status"].lower().startswith("optimal") and r["rel_diff"] <= REL_TOL


def plot(path: Path) -> None:
    rows = parse(path)
    if not rows:
        print(f"skip {path.name}: no results")
        return
    names = [r["solver"] for r in rows]
    colors = [COLORS.get(n, "#888888") for n in names]
    fig, axes = plt.subplots(1, 3, figsize=(14, 4.5))
    fig.suptitle(f"{path.stem}  (eps=1e-6, reference: {names[0]})")

    ax = axes[0]
    bars = ax.bar(names, [max(r["iters"], 1) for r in rows], color=colors)
    ax.set_yscale("log")
    ax.set_title("Iterations (simplex / IPM / PDLP)")
    ax.bar_label(bars, labels=[str(r["iters"]) for r in rows], fontsize=8)

    ax = axes[1]
    bars = ax.bar(names, [r["time"] for r in rows], color=colors)
    ax.set_yscale("log")
    ax.set_title("Solve time (s)")
    ax.bar_label(bars, labels=[f"{r['time']:.2f}" for r in rows], fontsize=8)

    ax = axes[2]
    diffs = [max(r["rel_diff"], 1e-16) for r in rows]
    bars = ax.bar(names, diffs, color=["#1a9850" if is_right(r) else "#d73027" for r in rows])
    ax.set_yscale("log")
    ax.axhline(REL_TOL, ls="--", color="gray", lw=1)
    ax.set_title(f"Objective rel. diff (green = right, tol {REL_TOL:g})")
    ax.bar_label(
        bars,
        labels=[("OK " if is_right(r) else "WRONG ") + r["status"] for r in rows],
        fontsize=7,
    )

    for ax in axes:
        ax.grid(axis="y", alpha=0.3)
    fig.tight_layout()
    out = path.with_suffix(".png")
    fig.savefig(out, dpi=120)
    plt.close(fig)
    print(f"wrote {out}")


if __name__ == "__main__":
    root = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).parent)
    for txt in sorted(root.glob("lp*.txt")):
        plot(txt)
