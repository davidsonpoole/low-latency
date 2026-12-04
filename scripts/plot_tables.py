#!/usr/bin/env python3
"""Render the stats/ comparisons as PNG tables: latency and perf counters, one table per
experiment plus a combined table across every step. Every number is the median across a
build's runs. Experiments and steps are defined in plot_cdfs.py.

usage: scripts/plot_tables.py [out_dir]     (needs matplotlib; default out_dir stats/tables)
"""
import statistics as st, sys, textwrap
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

from plot_cdfs import COMPARISONS, PROGRESSION, LOO, LOO_FILE, RECHECK, RECHECK_FILE, STATS, s, series, SURFACE, INK, INK2, MUTED, GRID, AXIS

OUT = Path(sys.argv[1]) if len(sys.argv) > 1 else STATS / "tables"
STRIPE, GOOD, BAD = "#f4f3ef", "#006300", "#d03b3b"


def fmt_ns(v):
    if v >= 1e6: return f"{v / 1e6:.2f} ms"
    if v >= 1e4: return f"{v / 1e3:.1f} µs"
    if v >= 1e3: return f"{v / 1e3:.2f} µs"
    return f"{v:.1f} ns"


def per_msg(key, digits=1):
    def get(r):
        return r[key] / r["messages"] if key in r else None
    return get, lambda v: f"{v:,.{digits}f}"


def per_kmsg(key):
    def get(r):
        return 1000 * r[key] / r["messages"] if key in r else None
    return get, lambda v: f"{v:,.1f}"


LAT = [(k, (lambda k: lambda r: r[k])(k), fmt_ns, "lower") for k in
       ("mean", "p50", "p90", "p99", "p99.9", "p99.99", "p99.999", "max")]
PERF = [
    ("cycles / msg", *per_msg("cycles"), "lower"),
    ("instructions / msg", *per_msg("instructions"), "lower"),
    ("IPC", lambda r: r["instructions"] / r["cycles"] if "cycles" in r else None, lambda v: f"{v:.2f}", None),
    ("branch misses / msg", *per_msg("branch-misses", 2), "lower"),
    ("L1D misses / msg", *per_msg("L1-dcache-load-misses", 2), "lower"),
    ("LLC misses / msg", *per_msg("LLC-load-misses", 3), "lower"),
    ("dTLB misses / 1k msgs", *per_kmsg("dTLB-load-misses"), "lower"),
    ("elapsed (s)", lambda r: r.get("elapsed"), lambda v: f"{v:.1f}", "lower"),
    ("user (s)", lambda r: r.get("user"), lambda v: f"{v:.2f}", "lower"),
    ("sys (s)", lambda r: r.get("sys"), lambda v: f"{v:.2f}", "lower"),
]
FOOT_LAT = "Median across each build's runs. max is a single sample per run, so it is noisy."
FOOT_PERF = ("Median across each build's runs.  † user-mode counters only (before perf_event_paranoid=1)  "
             "‡ perf multiplexed counters, values are scaled estimates.  — not recorded")


def median(ser, get):
    vals = [v for v in (get(r) for r in ser["rows"]) if v is not None]
    return st.median(vals) if vals else None


def marks(ser):
    rows = ser["rows"]
    return ("†" if any(r.get("user_only") for r in rows) else "") + \
           ("‡" if any(r.get("multiplexed") for r in rows) else "")


def delta(v, base, better):
    """(text, color) for v relative to base."""
    if v is None or base is None or base == 0:
        return "", MUTED
    d = (v / base - 1) * 100
    if abs(d) < 1:
        return f"± {d:+.1f}%", MUTED
    arrow = "▼" if d < 0 else "▲"
    if better is None:
        return f"{arrow} {d:+.0f}%", INK2
    good = (d < 0) == (better == "lower")
    precise = abs(d) < 10 or 99 <= abs(d) < 100   # keep -99.7% from rounding to -100%
    return f"{arrow} {d:+.1f}%" if precise else f"{arrow} {d:+.0f}%", GOOD if good else BAD


class Table:
    """Grid drawn in inch coordinates: one Axes covering the whole figure."""

    def __init__(self, widths, n_rows, row_h, title, subtitle, footnote):
        self.widths, self.row_h = widths, row_h
        self.x0 = [0.3 + sum(widths[:i]) for i in range(len(widths))]
        self.W = 0.6 + sum(widths)
        self.top = 1.0                       # space for title + subtitle
        self.head_h = 0.45
        foot = textwrap.wrap(footnote, int((self.W - 0.6) / 0.062))   # ~0.062 in per character at 8 pt
        self.foot_h = 0.55 + 0.16 * (len(foot) - 1)
        self.H = self.top + self.head_h + n_rows * row_h + self.foot_h
        self.fig = plt.figure(figsize=(self.W, self.H), dpi=160)
        self.fig.patch.set_facecolor(SURFACE)
        self.ax = self.fig.add_axes([0, 0, 1, 1])
        self.ax.set_xlim(0, self.W)
        self.ax.set_ylim(self.H, 0)
        self.ax.axis("off")
        self.text(0.3, 0.42, title, size=15, weight="bold", color=INK)
        self.text(0.3, 0.74, subtitle, size=9.5, color=INK2)
        for i, line in enumerate(foot):
            self.text(0.3, self.H - self.foot_h + 0.3 + 0.16 * i, line, size=8, color=MUTED)
        y = self.top + self.head_h
        self.ax.plot([0.3, self.W - 0.3], [y, y], color=AXIS, linewidth=1)

    def text(self, x, y, t, ha="left", **kw):
        kw.setdefault("color", INK)
        kw.setdefault("size", 10)
        self.ax.text(x, y, t, ha=ha, va="center", **kw)

    def header(self, labels):
        y = self.top + self.head_h / 2
        for i, lbl in enumerate(labels):
            if i == 0:
                self.text(self.x0[0] + 0.1, y, lbl, color=INK2, size=9.5, weight="bold")
            else:
                self.text(self.x0[i] + self.widths[i] - 0.1, y, lbl, ha="right", color=INK2, size=9.5, weight="bold")

    def row(self, r, label, cells, bold=False, rule=False):
        """cells: [(value_text, delta_text, delta_color)]"""
        y0 = self.top + self.head_h + r * self.row_h
        if r % 2 == 1:
            self.ax.add_patch(plt.Rectangle((0.3, y0), self.W - 0.6, self.row_h, color=STRIPE, linewidth=0))
        if rule:
            self.ax.plot([0.3, self.W - 0.3], [y0, y0], color=AXIS, linewidth=1)
        weight = "bold" if bold else "normal"
        self.text(self.x0[0] + 0.1, y0 + self.row_h / 2, label, weight=weight)
        for i, (val, dtxt, dcol) in enumerate(cells, start=1):
            x = self.x0[i] + self.widths[i] - 0.1
            if dtxt:
                self.text(x, y0 + self.row_h * 0.36, val, ha="right", weight=weight)
                self.text(x, y0 + self.row_h * 0.72, dtxt, ha="right", size=8, color=dcol)
            else:
                self.text(x, y0 + self.row_h / 2, val, ha="right", weight=weight)

    def save(self, path):
        y = self.H - self.foot_h
        self.ax.plot([0.3, self.W - 0.3], [y, y], color=GRID, linewidth=0.8)
        self.fig.savefig(path, facecolor=SURFACE)
        plt.close(self.fig)
        print(path)


def comparison(name, title, sers, metrics, kind, footnote):
    """Metrics as rows, builds side by side; later builds show the change vs the first."""
    labels = [ser["label"] + (marks(ser) if kind == "perf" else "") for ser in sers]
    col_w = max(1.7, max(len(l) for l in labels) * 0.085 + 0.3)
    t = Table([2.2] + [col_w] * len(sers), len(metrics), 0.5, f"{title} — {kind}",
              f"Change shown against {sers[0]['label']}", footnote)
    t.header(["metric"] + labels)
    for r, (label, get, fmt, better) in enumerate(metrics):
        base = median(sers[0], get)
        cells = []
        for i, ser in enumerate(sers):
            v = median(ser, get)
            d = delta(v, base, better) if i else ("", MUTED)
            cells.append((fmt(v) if v is not None else "—", *d))
        t.row(r, label, cells)
    t.save(OUT / kind / f"{name}.png")


def combined(metrics, kind, footnote):
    """Steps as rows, metrics as columns; each step shows the change vs the step before."""
    sers = [s(k) for k in PROGRESSION]
    col_w = max(1.15, max(len(m[0]) for m in metrics) * 0.075 + 0.25)
    t = Table([2.9] + [col_w] * len(metrics), len(sers) + 1, 0.5,
              f"Every step — {kind}", "Change shown against the step before; last row is the total", footnote)
    t.header(["step"] + [m[0] for m in metrics])
    for r, ser in enumerate(sers):
        cells = []
        for label, get, fmt, better in metrics:
            v = median(ser, get)
            d = delta(v, median(sers[r - 1], get), better) if r else ("", MUTED)
            cells.append((fmt(v) if v is not None else "—", *d))
        t.row(r, f"{r}. {ser['label']}" + (marks(ser) if kind == "perf" else ""), cells)
    cells = []
    for label, get, fmt, better in metrics:
        a, b = median(sers[0], get), median(sers[-1], get)
        txt, col = delta(b, a, better)
        cells.append((f"{a / b:.1f}× lower" if better == "lower" and b < a else f"{b / a:.2f}×", txt, col))
    t.row(len(sers), "Total: first → last", cells, bold=True, rule=True)
    t.save(OUT / f"{kind}-all-steps.png")


def leave_one_out(metrics, kind, footnote, file=LOO_FILE, builds=LOO, name="leave-one-out", title="Leave one out"):
    """The final build, then one row per feature left out, each showing the change vs the final build."""
    if not (STATS / file).exists():
        return
    sers = [series(file, build, label) for build, label in builds]
    col_w = max(1.15, max(len(m[0]) for m in metrics) * 0.075 + 0.25)
    t = Table([3.6] + [col_w] * len(metrics), len(sers), 0.5, f"{title} — {kind}",
              "Each row is the final build with one feature removed; change shown against the final build "
              "(red = worse without it, so the feature helps)", footnote)
    t.header(["build"] + [m[0] for m in metrics])
    for r, ser in enumerate(sers):
        cells = []
        for label, get, fmt, better in metrics:
            v = median(ser, get)
            d = delta(v, median(sers[0], get), better) if r else ("", MUTED)
            cells.append((fmt(v) if v is not None else "—", *d))
        t.row(r, ser["label"] + (marks(ser) if kind == "perf" else ""), cells, bold=r == 0)
    t.save(OUT / f"{kind}-{name}.png")


def main():
    for kind in ("latency", "perf"):
        (OUT / kind).mkdir(parents=True, exist_ok=True)
    for name, title, sers in COMPARISONS:
        comparison(name, title, sers, LAT, "latency", FOOT_LAT)
        comparison(name, title, sers, PERF, "perf", FOOT_PERF)
    runs = ("  All steps rerun on Dec 3: 0-5 normal boot with THP off, 6-8 same boot with THP on, "
            "9-11 isolated boot (4 MB readahead + none scheduler from step 10).")
    combined(LAT, "latency", FOOT_LAT + runs)
    combined(PERF, "perf", FOOT_PERF + runs)
    loo = "  One interleaved batch on Dec 3, isolated boot, 4 MB readahead + none scheduler, THP on."
    leave_one_out(LAT, "latency", FOOT_LAT + loo)
    leave_one_out(PERF, "perf", FOOT_PERF + loo)
    re = ("  One interleaved batch on Dec 3, isolated boot, 4 MB readahead + none scheduler, THP on, "
          "page cache dropped before every run.")
    for metrics, kind, foot in ((LAT, "latency", FOOT_LAT), (PERF, "perf", FOOT_PERF)):
        leave_one_out(metrics, kind, foot + re, RECHECK_FILE, RECHECK, "leave-one-out-recheck",
                      "Leave one out, recheck")


if __name__ == "__main__":
    main()
