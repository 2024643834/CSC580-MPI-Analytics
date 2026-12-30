"""Turns the benchmark CSV files into tables (tables.md) and the 5 required charts.

Usage: python analyze.py results/cluster
Role:  Performance Analyst (Member 4 - Iman)
"""
import sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd

DIST = "Data Distribution"
TASKS = ["Basic Statistics", "Histogram", "Sorting",
         "Pearson Correlation", "Moving Average", "Outlier Detection"]
ONLY, ALL = "6 tasks only", "Including distribution"
MEDIUM = 10_000_000

COLORS = ["#257de0", "#f47230", "#00b894", "#f2a600"]
INK, MUTED, GRID = "#191919", "#666666", "#e4e4e4"
plt.rcParams.update({
    "font.family": "sans-serif", "font.sans-serif": ["Segoe UI", "DejaVu Sans"], "font.size": 10,
    "text.color": INK, "axes.labelcolor": MUTED, "xtick.color": MUTED, "ytick.color": MUTED,
    "axes.edgecolor": GRID, "axes.spines.top": False, "axes.spines.right": False,
    "axes.axisbelow": True, "grid.color": GRID, "legend.frameon": False, "savefig.dpi": 200,
})


# ------------------------------------------------------------------- metrics
def speedup(t_seq, t_par):
    return t_seq / t_par


def metrics(t_seq, t_par, p):
    s = speedup(t_seq, t_par)
    return {"T_seq (ms)": t_seq, "T_par (ms)": t_par, "Speedup": s,
            "Efficiency (%)": s / p * 100, "Overhead P*Tpar-Tseq (ms)": p * t_par - t_seq}


def serial_fraction(s, p):
    """Amdahl's Law solved for f (Karp-Flatt metric), kept within 0..1."""
    return min(1.0, max(0.0, (1 / s - 1 / p) / (1 - 1 / p)))


def amdahl(f, p):
    return 1 / (f + (1 - f) / p)


class Data:
    """Median wall time per task, over the repeated runs."""

    def __init__(self, folder):
        self.raw = pd.read_csv(folder / "timings.csv")
        self.results = pd.read_csv(folder / "results.csv")
        wall = self.raw[self.raw["rank"] == 0]
        self.wall = wall.groupby(["program", "n", "ranks", "task"]).wall_ms.median()
        seq, mpi = (wall[wall.program == p] for p in ("sequential", "mpi"))
        self.sizes = sorted(set(seq.n) & set(mpi.n))
        if not self.sizes:
            sys.exit("Need sequential and MPI runs of the same size.")
        self.p = int(mpi.ranks.max())
        self.main = MEDIUM if MEDIUM in self.sizes else self.sizes[-1]
        self.nodes = int(mpi.nodes.max())

    def seq(self, n, task=None):
        return self.wall["sequential", n, 1, task] if task else sum(self.seq(n, t) for t in TASKS)

    def mpi(self, n, p, task=None):
        return self.wall["mpi", n, p, task] if task else sum(self.mpi(n, p, t) for t in TASKS)

    def mpi_all(self, n, p):
        return self.mpi(n, p) + self.mpi(n, p, DIST)

    def ranks_for(self, n):
        return sorted(k[2] for k in self.wall.index if k[0] == "mpi" and k[1] == n and k[3] == DIST)

    def per_rank(self, n, p):
        r = self.raw[(self.raw.program == "mpi") & (self.raw.n == n) & (self.raw.ranks == p)]
        return r.groupby(["task", "rank"])[["compute_ms", "comm_ms"]].median()


# -------------------------------------------------------------------- tables
def md_table(rows):
    df = pd.DataFrame(rows)

    def cell(v):
        return f"{v:,.2f}" if isinstance(v, float) else f"{v:,}" if isinstance(v, int) else str(v)
    lines = ["| " + " | ".join(df.columns) + " |", "|" + "---|" * len(df.columns)]
    lines += ["| " + " | ".join(cell(v) for v in row) + " |" for row in df.itertuples(index=False)]
    return "\n".join(lines)


def verify(d):
    """Every MPI result must equal the sequential one (tolerance for rounding of sums)."""
    keys = ["n", "window", "bins", "metric"]
    seq = d.results[d.results.program == "sequential"].groupby(keys).value.first().rename("expected")
    mpi = d.results[d.results.program == "mpi"].join(seq, on=keys, how="inner")
    bad = mpi[~np.isclose(mpi.value, mpi.expected, rtol=1e-9, atol=0)]
    text = f"{len(mpi) - len(bad)} of {len(mpi)} MPI results match the sequential results (tolerance 1e-9)."
    if len(bad):
        text += "\n\n**MISMATCH:** " + ", ".join(sorted(set(bad.metric)))
    return text, not len(bad)


def build_tables(d):
    n, p = d.main, d.p
    out = ["# Benchmark results", f"{p} MPI processes on {d.nodes} laptop(s). Times are medians of the repeated runs."]
    if d.nodes < p:
        out.append("**LOCAL TEST: the processes shared one or more laptops. Do not use as cluster results.**")
    text, ok = verify(d)
    out += ["## Correctness", text]

    rows = [{"Task": t, **metrics(d.seq(n, t), d.mpi(n, p, t), p)} for t in TASKS]
    rows += [{"Task": ONLY, **metrics(d.seq(n), d.mpi(n, p), p)},
             {"Task": ALL, **metrics(d.seq(n), d.mpi_all(n, p), p)}]
    out += [f"## EXP-1 and EXP-3: sequential vs MPI per task, {n:,} rows", md_table(rows)]

    if d.sizes[-1] != n:
        big = d.sizes[-1]
        rows = [{"Task": t, **metrics(d.seq(big, t), d.mpi(big, p, t), p)} for t in TASKS]
        out += [f"## EXP-3 at the largest size: {big:,} rows", md_table(rows)]

    rows = []
    for size in d.sizes:
        rows += [{"Rows": size, "Scope": ONLY, **metrics(d.seq(size), d.mpi(size, p), p)},
                 {"Rows": size, "Scope": ALL, **metrics(d.seq(size), d.mpi_all(size, p), p)}]
    out += ["## EXP-2: dataset size", md_table(rows)]

    weak = sorted((k[2], k[1]) for k in d.wall.index
                  if k[0] == "mpi" and k[3] == DIST and k[1] * p == n * k[2])
    if len(weak) > 1:
        base = d.mpi(weak[0][1], weak[0][0])
        out += ["### Weak scaling (same number of rows per process)",
                md_table([{"Processes": q, "Rows": size, "6 tasks (ms)": d.mpi(size, q),
                           "Weak efficiency (%)": base / d.mpi(size, q) * 100} for q, size in weak])]

    per = d.per_rank(n, p).groupby("task").mean()
    rows = []
    for t in [DIST] + TASKS:
        c, m = per.loc[t]
        rows.append({"Task": t, "Computation (ms)": float(c), "MPI + waiting (ms)": float(m),
                     "MPI share (%)": float(m / (c + m) * 100)})
    out += [f"## EXP-4: communication overhead, {n:,} rows (mean over processes)", md_table(rows)]

    rows = [{"Processes": q, "6 tasks (ms)": d.mpi(n, q), "Distribution (ms)": d.mpi(n, q, DIST),
             "Speedup, 6 tasks": speedup(d.seq(n), d.mpi(n, q)),
             "Speedup, incl. distribution": speedup(d.seq(n), d.mpi_all(n, q))} for q in d.ranks_for(n)]
    out += [f"## EXP-5: number of nodes, {n:,} rows", md_table(rows)]
    return "\n\n".join(out) + "\n", ok


# -------------------------------------------------------------------- charts
def finish(fig, d, folder, name, title, subtitle):
    if d.nodes < d.p:
        subtitle += "   |   LOCAL TEST on one laptop, not cluster results"
    fig.suptitle(title, x=0.01, ha="left", fontsize=13, fontweight="bold")
    fig.text(0.01, 0.905, subtitle, ha="left", color=MUTED, fontsize=9)
    fig.tight_layout(rect=(0, 0, 1, 0.9))
    fig.savefig(folder / name)
    plt.close(fig)


def number(v):
    return f"{v:,.0f}" if v >= 100 else f"{v:.1f}"


def log_if_wide(axis, values, label):
    """Log scale when the values differ by more than 50x, else small ones are invisible."""
    if max(values) / min(values) <= 50:
        return False
    (axis.axes.set_xscale if axis.axis_name == "x" else axis.axes.set_yscale)("log")
    axis.set_major_formatter(lambda v, _: f"{v:,.0f}" if v >= 1 else f"{v:g}")
    axis.set_minor_formatter(lambda v, _: "")
    axis.set_label_text(label + ", log scale")
    return True


def chart_time(d, folder):
    n, p, h = d.main, d.p, 0.34
    fig, ax = plt.subplots(figsize=(8, 5))
    y = np.arange(len(TASKS))
    for i, (label, values) in enumerate([("Sequential", [d.seq(n, t) for t in TASKS]),
                                         (f"MPI, {p} processes", [d.mpi(n, p, t) for t in TASKS])]):
        bars = ax.barh(y + (i - 0.5) * (h + 0.04), values, h, color=COLORS[i], label=label)
        ax.bar_label(bars, [number(v) for v in values], padding=3, fontsize=8, color=INK)
    ax.set_yticks(y, TASKS)
    ax.invert_yaxis()
    ax.margins(x=0.1)
    ax.set_xlabel("Execution time (ms)")
    times = [f(t) for t in TASKS for f in (lambda t: d.seq(n, t), lambda t: d.mpi(n, p, t))]
    if log_if_wide(ax.xaxis, times, "Execution time (ms)"):
        ax.set_xlim(1, max(times) * 4)
    ax.set_ylabel("Analytical task")
    ax.grid(axis="x")
    ax.legend(loc="upper center", bbox_to_anchor=(0.5, -0.12), ncol=2)
    finish(fig, d, folder, "1_execution_time.png", "Execution time per task: sequential vs MPI",
           f"{n:,} rows, median of repeated runs")


def chart_speedup(d, folder):
    fig, ax = plt.subplots(figsize=(8, 4.8))
    x = np.arange(len(d.sizes))
    lowest = min(speedup(d.seq(n), d.mpi_all(n, d.p)) for n in d.sizes)
    for i, (label, f) in enumerate([(ONLY, d.mpi), (ALL, d.mpi_all)]):
        s = [speedup(d.seq(n), f(n, d.p)) for n in d.sizes]
        ax.plot(x, s, color=COLORS[i], lw=2, marker="o", ms=8, mec="white", mew=1.5, label=label)
        for xi, si in zip(x, s):
            ax.annotate(f"{si:.3f}x" if si < 0.1 else f"{si:.2f}x", (xi, si), xytext=(0, 9 if i == 0 else -17),
                        textcoords="offset points", ha="center", fontsize=9)
    for level, label in [(1, "1x = same as\nsequential"), (d.p, f"{d.p}x = ideal")]:
        ax.axhline(level, color=MUTED, lw=1.2, ls=(0, (6, 4)), zorder=1)
        ax.text(1.01, level, label, va="center", color=MUTED, fontsize=8, transform=ax.get_yaxis_transform())
    ax.set_xticks(x, [f"{n:,}" for n in d.sizes])
    ax.set_xlim(-0.27, len(d.sizes) - 0.7)
    ax.set_ylim(0, max(ax.get_ylim()[1], d.p * 1.12))
    ax.set_xlabel("Dataset size (rows)")
    ax.set_ylabel("Speedup (Tseq / Tpar)")
    if log_if_wide(ax.yaxis, [lowest, d.p], "Speedup (Tseq / Tpar)"):
        ax.set_ylim(lowest / 2, d.p * 1.8)
    ax.grid(axis="y")
    ax.legend(loc="upper center", bbox_to_anchor=(0.5, -0.14), ncol=2)
    finish(fig, d, folder, "2_speedup_vs_size.png", "Speedup vs dataset size", f"MPI with {d.p} processes")


def chart_breakdown(d, folder):
    n, p = d.main, d.p
    per = d.per_rank(n, p)
    fig, axes = plt.subplots(2, 1, figsize=(9, 6.6), sharex=True)
    width = 0.8 / p
    x = np.arange(len(TASKS))
    for ax, column, label in [(axes[0], "compute_ms", "Computation (ms)"), (axes[1], "comm_ms", "MPI + waiting (ms)")]:
        for r in range(p):
            values = [per.loc[(t, r), column] for t in TASKS]
            ax.bar(x + (r - (p - 1) / 2) * width, values, width * 0.9, color=COLORS[r % 4], label=f"Rank {r}")
        ax.set_ylabel(label)
        column_values = [max(per.loc[(t, r), column], 0.1) for t in TASKS for r in range(p)]
        log_if_wide(ax.yaxis, column_values, label)
        ax.grid(axis="y")
    axes[0].legend(ncol=p, loc="lower center", bbox_to_anchor=(0.5, 1.0))
    axes[1].set_xticks(x, [t.replace(" ", "\n") for t in TASKS])
    axes[1].set_xlabel("Analytical task")
    finish(fig, d, folder, "3_task_breakdown.png", f"MPI time breakdown per task on each of {p} processes",
           f"{n:,} rows; the panels have different scales; data distribution is not shown (see EXP-4 table)")


def chart_efficiency(d, folder):
    n, p = d.main, d.p
    fig, ax = plt.subplots(figsize=(8, 4.8))
    values = [metrics(d.seq(n, t), d.mpi(n, p, t), p)["Efficiency (%)"] for t in TASKS]
    bars = ax.barh(TASKS, values, 0.45, color=COLORS[0])
    ax.bar_label(bars, [f"{v:.0f}%" for v in values], padding=4, color=INK)
    ax.axvline(100, color=MUTED, lw=1.5, ls=(0, (6, 4)))
    ax.text(100, -0.62, " Ideal 100%", color=MUTED, fontsize=8, va="center")
    ax.set_ylim(len(TASKS) - 0.5, -0.85)
    ax.set_xlim(0, max(118, max(values) * 1.12))
    ax.set_xlabel("Parallel efficiency (%) = speedup / processes x 100")
    ax.set_ylabel("Analytical task")
    ax.grid(axis="x")
    finish(fig, d, folder, "4_efficiency.png", "Parallel efficiency per task", f"{n:,} rows, {p} processes")


def chart_amdahl(d, folder):
    """f is measured with 2 processes only, then used to predict the other counts."""
    n = d.main
    ranks = [q for q in d.ranks_for(n) if q > 1]
    fig, ax = plt.subplots(figsize=(8, 5.6))
    top = max(ranks)
    curve = np.linspace(1, top, 100)
    ax.plot(curve, curve, color=MUTED, lw=1.2, ls=(0, (2, 3)), label="Ideal (f = 0)")
    lowest = min(speedup(d.seq(n), d.mpi_all(n, q)) for q in ranks)
    for i, (label, f_time) in enumerate([(ONLY, d.mpi), (ALL, d.mpi_all)]):
        actual = [speedup(d.seq(n), f_time(n, q)) for q in ranks]
        f = serial_fraction(actual[0], ranks[0])
        ax.plot(curve, amdahl(f, curve), color=COLORS[i], lw=4 - 2 * i, ls=(0, (6, 3)),
                label=f"Amdahl, {label} (f = {f:.2f}{', the maximum' if f == 1 else ''})")
        ax.plot(ranks, actual, color=COLORS[i], lw=0, marker="o", ms=9, mec="white", mew=1.5, label=f"Actual, {label}")
    ax.set_xticks(range(1, top + 1))
    ax.set_ylim(0, top * 1.05)
    ax.set_xlabel("Number of processes (P)")
    ax.set_ylabel("Speedup (Tseq / Tpar)")
    ax.grid(axis="y")
    if log_if_wide(ax.yaxis, [lowest, top], "Speedup (Tseq / Tpar)"):
        ax.set_ylim(lowest / 2, top * 1.5)
    ax.legend(loc="upper center", bbox_to_anchor=(0.5, -0.13), ncol=2, fontsize=9)
    finish(fig, d, folder, "5_amdahl.png", "Amdahl's Law: theoretical vs actual speedup",
           f"{n:,} rows; f is calculated from the measured speedup at P = {ranks[0]}")


def chart_task_speedup(d, folder):
    """Extra chart: which tasks become faster than sequential when the data grows."""
    fig, ax = plt.subplots(figsize=(9, 5))
    width = 0.8 / len(d.sizes)
    x = np.arange(len(TASKS))
    for i, size in enumerate(d.sizes):
        values = [speedup(d.seq(size, t), d.mpi(size, d.p, t)) for t in TASKS]
        bars = ax.bar(x + (i - (len(d.sizes) - 1) / 2) * width, values, width * 0.9, color=COLORS[i % 4], label=f"{size:,} rows")
        ax.bar_label(bars, [f"{v:.2f}" for v in values], padding=2, fontsize=8, color=INK)
    ax.axhline(1, color=MUTED, lw=1.5, ls=(0, (6, 4)))
    ax.text(1.01, 1, "1x = same as\nsequential", va="center", color=MUTED, fontsize=8, transform=ax.get_yaxis_transform())
    ax.set_xticks(x, [t.replace(" ", "\n") for t in TASKS])
    ax.margins(y=0.12)
    ax.set_xlabel("Analytical task")
    ax.set_ylabel("Speedup (Tseq / Tpar)")
    ax.grid(axis="y")
    ax.legend(loc="lower center", bbox_to_anchor=(0.5, 1.0), ncol=len(d.sizes))
    finish(fig, d, folder, "6_task_speedup.png", "Speedup per task and dataset size", f"MPI with {d.p} processes; data distribution not included")


def main():
    if len(sys.argv) != 2:
        sys.exit("usage: python analyze.py <results folder>")
    folder = Path(sys.argv[1])
    d = Data(folder)
    if d.p < 2:
        sys.exit("Need an MPI run with at least 2 processes.")
    tables, ok = build_tables(d)
    (folder / "tables.md").write_text(tables, encoding="utf-8")
    print(tables)
    for chart in (chart_time, chart_speedup, chart_breakdown, chart_efficiency, chart_amdahl, chart_task_speedup):
        chart(d, folder)
    print(f"Saved tables.md and 6 charts in {folder.resolve()}")
    if not ok:
        sys.exit("ERROR: some MPI results differ from the sequential results.")


if __name__ == "__main__":
    main()
