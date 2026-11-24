#!/usr/bin/env python3
"""Plot latency CDFs from the stats/ files.

The benchmark only prints percentiles, so each curve passes through p50, p90, p99, p99.9,
p99.99 and p99.999. The max is left out: it is a single sample and swamps the scale.
The y axis is in "nines" so the tail gets as much room as the body. Thick line = median
across a build's runs, thin lines = the individual runs.

usage: scripts/plot_cdfs.py [out_dir]     (needs matplotlib; default out_dir stats/cdf)
"""
import math, re, statistics as st, sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.ticker import FixedLocator, FuncFormatter, LogLocator, NullFormatter

ROOT = Path(__file__).resolve().parent.parent
STATS = ROOT / "stats"
OUT = Path(sys.argv[1]) if len(sys.argv) > 1 else STATS / "cdf"

PCTS = [("p50", 0.5), ("p90", 0.9), ("p99", 0.99), ("p99.9", 0.999),
        ("p99.99", 0.9999), ("p99.999", 0.99999)]
NINES = [-math.log10(1 - p) for _, p in PCTS]
TICK_LABELS = [k for k, _ in PCTS]

# Reference palette (dataviz skill): categorical slots in fixed order, an ordinal blue ramp, chrome.
CATEGORICAL = ["#2a78d6", "#eb6834", "#1baf7a", "#eda100"]
# Thirteen distinct line colours for the all-steps plot: five extra hues for the early steps (spread
# out on the right of the plot) followed by the palette's eight slots in fixed order for the later
# steps, which bunch together. Checked with the dataviz validator: lightness band, chroma floor,
# adjacent CVD separation and the normal-vision floor all pass.
STEP_COLORS = ["#8d6e00", "#00a5c8", "#a33b8f", "#7cb518", "#b5651d",
               "#2a78d6", "#eb6834", "#1baf7a", "#eda100", "#e87ba4", "#008300", "#6250d6", "#e34948"]
RAMP = ["#86b6ef", "#6da7ec", "#5598e7", "#3987e5", "#2a78d6", "#256abf",
        "#1c5cab", "#184f95", "#104281", "#0d366b"]
SURFACE, INK, INK2, MUTED, GRID, AXIS = "#fcfcfb", "#0b0b0b", "#52514e", "#898781", "#e1e0d9", "#c3c2b7"


def parse(path):
    """{build: [run dict]}. A run's latency numbers come before its perf 'stats for' line and its
    counters after it. Counter names lose any ':u' suffix (user_only=True); a trailing '(66%)'
    means perf multiplexed that counter (multiplexed=True)."""
    runs, cur, prev = {}, {}, None
    for line in open(path):
        m = re.match(r"\s+(mean|p50|p90|p99|p99\.9|p99\.99|p99\.999|max)\s+([\d.]+)\s*$", line)
        if m:
            cur[m.group(1)] = float(m.group(2))
            continue
        m = re.match(r"messages:\s+(\d+)", line)
        if m:
            cur["messages"] = int(m.group(1))
            continue
        m = re.search(r"stats for 'taskset -c \d+ (\S+)", line)
        if m:
            prev = cur if all(k in cur for k, _ in PCTS) else None
            if prev is not None:
                runs.setdefault(m.group(1), []).append(prev)
            cur = {}
            continue
        if prev is None:
            continue
        m = re.match(r"\s+([\d,]+)\s+([A-Za-z][\w.-]*?)(:u)?\s*(\([\d.]+%\))?\s*$", line)
        if m:
            prev[m.group(2)] = int(m.group(1).replace(",", ""))
            prev["user_only"] = prev.get("user_only", False) or bool(m.group(3))
            prev["multiplexed"] = prev.get("multiplexed", False) or bool(m.group(4))
            continue
        m = re.match(r"\s+([\d.]+) seconds (user|sys|time elapsed)", line)
        if m:
            prev[m.group(2).replace("time ", "")] = float(m.group(1))
    return runs


def series(file, build, label):
    runs = parse(STATS / file)[build]
    curves = [[r[k] for k, _ in PCTS] for r in runs]
    median = [st.median(c[i] for c in curves) for i in range(len(PCTS))]
    return {"label": label, "runs": curves, "median": median, "rows": runs}


# Experiments in the order they were run. Single-build files are compared with the step before.
B = "./orderbook"
STEPS = {
    "baseline": ("stats-11-11-26.txt", B, "Baseline (no hashing)"),
    "hash": ("stats-11-12-26.txt", B, "Hash map"),
    "thp": ("stats-11-11-26-tlb.txt", B, "Transparent Huge Pages"),
    "flat": ("stats-11-12-26-flatmap.txt", B, "Flat map"),
    "align": ("stats-11-12-26-alignment.txt", B, "Alignment"),
    # hugetlb and the bigger order map arrived together; the 4M build of the same session isolates each
    "huge4": ("stats-11-13-26-orderMapSize.txt", "./orderbook_4", "Reserved Huge Pages"),
    "map16": ("stats-11-13-26-orderMapSize.txt", "./orderbook_16", "16M order map"),
    "probe": ("stats-11-13-26-probe.txt", "./orderbook_2", "Single probe on order erase"),
    "sentinel": ("stats-11-14-26-sentinel.txt", B, "Sentinel"),
    "level": ("stats-11-14-26-restored.txt", "./orderbook_reverted", "Single probe on level erase"),
    # both single-probe changes (order erase, then level erase) as one step in the all-steps views
    "erase": ("stats-11-14-26-restored.txt", "./orderbook_reverted", "Single probe on erase"),
    "prefetch": ("stats-11-14-26-prefetch.txt", "./orderbook_prefetch", "Two-stage prefetch"),
    "neigh": ("stats-11-15-26-prefetchNeighbors.txt", "./orderbook_prefetchNeighbors", "+ neighbour prefetch"),
    # steps 9-12 rerun in one session on Nov 22 (iso: readahead 128 KB + mq-deadline; ra onwards: 4 MB + none)
    "iso": ("stats-11-22-26-isolated-core-rerun.txt", "./orderbook_prefetch", "Isolated core"),
    "ra": ("stats-11-22-26-tenThrough12-rerun.txt", "./orderbook_prefetch", "+ 4 MB readahead, none sched"),
    "lock": ("stats-11-22-26-memoryLocking20.txt", "./orderbook_memoryLocking", "+ POSIX read, fadvise, mlockall"),
    "fadvise": ("stats-11-22-26-tenThrough12-rerun.txt", "./orderbook_fadvise", "+ POSIX read, fadvise"),
    "lvl512": ("stats-11-22-26-tenThrough12-rerun.txt", "./orderbook_levelSize512", "Level maps start at 512 slots"),
}
s = lambda key: series(*STEPS[key])

COMPARISONS = [
    ("01-hash-map", "Hash map vs baseline", [s("baseline"), s("hash")]),
    ("02-thp", "Transparent Huge Pages", [s("hash"), s("thp")]),
    ("03-flat-map", "Flat map", [s("thp"), s("flat")]),
    ("04-alignment", "Alignment (reverted)", [s("flat"), s("align")]),
    ("05-order-pool-size", "Order pool size", [
        series("stats-11-12-26-orders4M.txt", B, "4M orders"),
        series("stats-11-12-26-orders8M.txt", B, "8M orders"),
        series("stats-11-12-26-orders16M.txt", B, "16M orders")]),
    ("05b-reserved-huge-pages", "Reserved Huge Pages", [s("flat"), s("huge4")]),
    ("06-order-map-size", "Order map size (hugetlb)", [
        series("stats-11-13-26-orderMapSize.txt", f"./orderbook_{n}", f"{n}M map") for n in (4, 8, 16, 32)]),
    ("07-probe", "Single probe on order erase", [
        series("stats-11-13-26-probe.txt", "./orderbook_1", "Two probes"), s("probe")]),
    ("08-sentinel", "Sentinel level (reverted)", [s("probe"), s("sentinel")]),
    ("09-sentinel-pool", "Sentinel pool (reverted)", [
        series("stats-11-14-26-sentinelPool.txt", f"./orderbook_{b}", lbl) for b, lbl in
        (("noSentinel", "No sentinel"), ("sentinelNoPool", "Sentinel, no pool"), ("sentinelPool", "Sentinel + pool"))]),
    ("10-level-erase", "Single probe on level erase", [
        series("stats-11-14-26-restored.txt", "./orderbook_noSentinel", "No sentinel"), s("level")]),
    ("11-prefetch", "Two-stage prefetch", [
        series("stats-11-14-26-prefetch.txt", "./orderbook_reverted", "No prefetch"), s("prefetch")]),
    ("12-neighbour-prefetch", "Neighbour prefetch (reverted)", [
        series("stats-11-15-26-prefetchNeighbors.txt", "./orderbook_prefetch", "Two-stage prefetch"), s("neigh")]),
    ("13-isolcpus", "Core isolation", [s("prefetch"), s("iso")]),
    ("14-readahead", "Readahead + I/O scheduler", [s("iso"), s("ra")]),
    ("15-memory-locking", "POSIX read + fadvise(DONTNEED) + mlockall", [
        series("stats-11-22-26-memoryLocking20.txt", "./orderbook_prefetch", "Two-stage prefetch"),
        series("stats-11-22-26-memoryLocking20.txt", "./orderbook_fadvise", "+ POSIX read, fadvise"),
        series("stats-11-22-26-memoryLocking20.txt", "./orderbook_memoryLocking", "+ mlockall")]),
    ("16-level-size-512", "Level maps start at 512 slots", [
        series("stats-11-22-26-tenThrough12-rerun.txt", "./orderbook_fadvise", "32 slots (POSIX read, fadvise)"), s("lvl512")]),
    ("00-first-vs-latest", "First run vs latest", [s("baseline"), s("lvl512")]),
]
PROGRESSION = ["baseline", "hash", "thp", "flat", "huge4", "map16", "erase", "prefetch", "iso", "ra", "fadvise", "lvl512"]


def axes(title, subtitle):
    fig, ax = plt.subplots(figsize=(10, 6.2), dpi=150)
    fig.patch.set_facecolor(SURFACE)
    ax.set_facecolor(SURFACE)
    ax.set_xscale("log")
    ax.xaxis.set_major_locator(LogLocator(base=10, subs=(1, 2, 5)))
    ax.xaxis.set_major_formatter(FuncFormatter(fmt_ns))
    ax.xaxis.set_minor_formatter(NullFormatter())
    ax.yaxis.set_major_locator(FixedLocator(NINES))
    ax.yaxis.set_major_formatter(FuncFormatter(lambda y, _: TICK_LABELS[min(range(len(NINES)), key=lambda i: abs(NINES[i] - y))]))
    ax.set_ylim(0, NINES[-1] + 0.25)
    ax.grid(True, which="major", color=GRID, linewidth=0.8)
    ax.set_axisbelow(True)
    for side in ("top", "right"):
        ax.spines[side].set_visible(False)
    for side in ("left", "bottom"):
        ax.spines[side].set_color(AXIS)
    ax.tick_params(colors=MUTED, labelcolor=INK2, labelsize=9)
    ax.set_xlabel("Latency per message (log scale)", color=INK2, fontsize=10)
    ax.set_ylabel("Percentile", color=INK2, fontsize=10)
    fig.text(0.07, 0.955, title, color=INK, fontsize=15, fontweight="bold", ha="left")
    fig.text(0.07, 0.915, subtitle, color=INK2, fontsize=9.5, ha="left")
    fig.subplots_adjust(left=0.09, right=0.97, top=0.86, bottom=0.1)
    return fig, ax


def fmt_ns(x, _):
    if x >= 1e6: return f"{x / 1e6:g} ms"
    if x >= 1e3: return f"{x / 1e3:g} µs"
    return f"{x:g} ns"


def draw(ax, ser, color, runs=True, width=2.0, style="-"):
    if runs:
        for c in ser["runs"]:
            ax.plot(c, NINES, color=color, linewidth=0.7, alpha=0.3)
    m = ser["median"]
    ax.plot(m, NINES, color=color, linewidth=width, linestyle=style, marker="o", markersize=4.5,
            markeredgecolor=SURFACE, markeredgewidth=1, label=ser["label"])


def legend(ax, **kw):
    kw.setdefault("loc", "lower right" if "bbox_to_anchor" not in kw else "lower left")
    leg = ax.legend(frameon=True, fontsize=9, labelcolor=INK, **kw)
    leg.get_frame().set_facecolor(SURFACE)
    leg.get_frame().set_edgecolor(GRID)


def summary(sers):
    first, last = sers[0]["median"], sers[-1]["median"]
    pct = lambda i: (last[i] / first[i] - 1) * 100
    text = (f"{sers[-1]['label']} vs {sers[0]['label']}:  p50 {pct(0):+.0f}%   p99 {pct(2):+.0f}%   "
            f"p99.9 {pct(3):+.0f}%   p99.99 {pct(4):+.0f}%")
    note = "   (medians of each build's runs)"
    return text + note if len(text + note) <= 150 else text   # keep the subtitle inside the figure


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    for name, title, sers in COMPARISONS:
        fig, ax = axes(title, summary(sers))
        for color, ser in zip(CATEGORICAL, sers):
            draw(ax, ser, color)
        legend(ax)
        fig.savefig(OUT / f"{name}.png", facecolor=SURFACE)
        plt.close(fig)
        print(OUT / f"{name}.png")

    sers = [s(k) for k in PROGRESSION]
    fig, ax = axes("Latency CDF across every kept step",
                   "Median of each step's runs. Reverted experiments omitted. " +
                   f"p99: {sers[0]['median'][2]:,.0f} → {sers[-1]['median'][2]:,.0f} ns")
    # one colour per step, aligned to the newest step; past twelve steps the oldest share a colour
    colors = STEP_COLORS[-len(sers):] if len(sers) <= len(STEP_COLORS) else \
        [STEP_COLORS[i % len(STEP_COLORS)] for i in range(len(sers))]
    for i, (color, ser) in enumerate(zip(colors, sers)):
        draw(ax, {**ser, "label": f"{i + 1}. {ser['label']}"}, color, runs=False, width=1.8)
    fig.set_size_inches(13.5, 6.2)                 # room for the legend beside the plot, not over it
    fig.subplots_adjust(left=0.07, right=0.73)
    legend(ax, title="Step (oldest first)", title_fontsize=9, bbox_to_anchor=(1.02, 0), borderaxespad=0)
    fig.savefig(OUT / "all-steps.png", facecolor=SURFACE)
    plt.close(fig)
    print(OUT / "all-steps.png")


if __name__ == "__main__":
    main()
