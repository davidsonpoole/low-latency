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


# Every step rebuilt from today's code with the later features stripped (build/steps/) and rerun on
# Dec 3 in three batches: 0-5 on a normal boot with THP off, 6-8 on the same boot with THP on
# (enabled=always, defrag=always), 9-11 on the isolated boot (9 with readahead 128 KB + mq-deadline,
# 10-11 with 4 MB + none). Readahead stayed at 128 KB + mq-deadline until step 10.
F05, F68, F9, F10 = ("stats-12-03-26-steps0-5.txt", "stats-12-03-26-steps6-8.txt",
                     "stats-12-03-26-step9.txt", "stats-12-03-26-steps10-11.txt")
STEPS = {
    "baseline": (F05, "./orderbook_s00_baseline", "Baseline (no hashing)"),
    "hash": (F05, "./orderbook_s01_hash", "Hash map for order storage"),
    "map8": (F05, "./orderbook_s02_map8M", "8M-slot order map"),
    "map16": (F05, "./orderbook_s02_map16M", "16M-slot order map"),
    "map32": (F05, "./orderbook_s02_map32", "32M-slot order map"),
    "flat": (F05, "./orderbook_s03_flat", "Flat price-level map"),
    "lvl512": (F05, "./orderbook_s04_lvl512", "Level maps start at 512 slots"),
    "erase": (F05, "./orderbook_s05_erase", "Single probe on erase"),
    "thp": (F68, "./orderbook_s05_erase", "Transparent Huge Pages"),
    "huge": (F68, "./orderbook_s07_hugetlb", "Reserved huge pages"),
    "prefetch": (F68, "./orderbook_s08_prefetch", "Two-stage prefetch"),
    "iso": (F9, "./orderbook_s08_prefetch", "Isolated core"),
    "ra": (F10, "./orderbook_s08_prefetch", "4 MB readahead, none sched"),
    "fadvise": (F10, "./orderbook_s11_fadvise", "POSIX read + fadvise"),
}
s = lambda key: series(*STEPS[key])

COMPARISONS = [
    ("01-hash-map", "1. Hash map for order storage", [s("baseline"), s("hash")]),
    ("02-order-map-size", "2. Order map preallocation", [
        {**s("hash"), "label": "4M slots"}, {**s("map8"), "label": "8M slots"},
        {**s("map16"), "label": "16M slots"}, {**s("map32"), "label": "32M slots"}]),
    ("03-flat-map", "3. Flat price-level map (no std::unordered_map)", [s("map32"), s("flat")]),
    ("04-level-size-512", "4. Level map preallocation (32 → 512 slots)", [
        {**s("flat"), "label": "32 slots"}, {**s("lvl512"), "label": "512 slots"}]),
    ("05-probe-on-erase", "5. Single probe on erase", [s("lvl512"), s("erase")]),
    ("06-thp", "6. Transparent Huge Pages", [{**s("erase"), "label": "THP off"}, {**s("thp"), "label": "THP on"}]),
    ("07-reserved-huge-pages", "7. Reserved huge pages", [s("thp"), s("huge")]),
    ("08-prefetch", "8. Two-stage prefetch", [s("huge"), s("prefetch")]),
    ("09-isolcpus", "9. Isolating the core from the kernel", [s("prefetch"), s("iso")]),
    ("10-readahead", "10. Readahead + no I/O scheduler", [s("iso"), s("ra")]),
    ("11-fadvise", "11. POSIX read + fadvise(DONTNEED)", [s("ra"), s("fadvise")]),
    ("00-first-vs-latest", "Baseline vs latest", [s("baseline"), s("fadvise")]),
]
# Leave-one-out: the final build, and the final build with one feature taken out (build/steps/loo/),
# interleaved in one batch on the isolated boot with 4 MB readahead + none scheduler. Isolation and
# readahead are system settings, so they can't be left out per build.
LOO_FILE = "stats-12-03-26-leave-one-out.txt"
LOO = [(f"./orderbook_loo_{b}", label) for b, label in (
    ("full", "Final build (everything)"),
    ("noHash", "− hashing (low bits of order ID)"),
    ("map4M", "− 32M map (4M slots)"),
    ("unorderedLevels", "− flat level map (std::unordered_map)"),
    ("levels32", "− 512-slot level maps (32 slots)"),
    ("doubleProbe", "− single probe on erase"),
    ("noTHP", "− transparent huge pages"),
    ("noHugetlb", "− reserved huge pages"),
    ("noPrefetch", "− two-stage prefetch"),
    ("noFadvise", "− POSIX read + fadvise (ifstream)"))]


# Recheck of the rows the first leave-one-out batch got wrong: page cache dropped before every run
# (compactPages.sh), and a final build with DirectMap::grow() kept out of line so insert() inlines
# again, which is how the build without hugetlb already compiled.
RECHECK_FILE = "stats-12-03-26-leave-one-out-recheck.txt"
RECHECK = [(f"./orderbook_loo_{b}", label) for b, label in (
    ("full", "Final build (everything)"),
    ("full_coldGrow", "Final build, cold grow()"),
    ("noHugetlb", "− reserved huge pages"),
    ("noFadvise", "− POSIX read + fadvise (ifstream)"))]


PROGRESSION = ["baseline", "hash", "map32", "flat", "lvl512", "erase", "thp", "huge", "prefetch", "iso", "ra",
               "fadvise"]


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
    fig, ax = axes("Latency CDF across every step",
                   "Median of each step's runs. " +
                   f"p99: {sers[0]['median'][2]:,.0f} → {sers[-1]['median'][2]:,.0f} ns")
    # one colour per step, aligned to the newest step; past twelve steps the oldest share a colour
    colors = STEP_COLORS[-len(sers):] if len(sers) <= len(STEP_COLORS) else \
        [STEP_COLORS[i % len(STEP_COLORS)] for i in range(len(sers))]
    for i, (color, ser) in enumerate(zip(colors, sers)):
        draw(ax, {**ser, "label": f"{i}. {ser['label']}"}, color, runs=False, width=1.8)
    fig.set_size_inches(13.5, 6.2)                 # room for the legend beside the plot, not over it
    fig.subplots_adjust(left=0.07, right=0.73)
    legend(ax, title="Step", title_fontsize=9, bbox_to_anchor=(1.02, 0), borderaxespad=0)
    fig.savefig(OUT / "all-steps.png", facecolor=SURFACE)
    plt.close(fig)
    print(OUT / "all-steps.png")


if __name__ == "__main__":
    main()
