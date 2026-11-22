#!/usr/bin/env python3
"""Line up slow messages from `orderbook --spikes` with kernel events from a perf trace of CPU 2.

    # 1. trace CPU 2 on CLOCK_MONOTONIC, started before the benchmark and stopped after it.
    #    Entry events only: the matcher ignores exits, and wildcards pull in events that may
    #    not open (perf then refuses to start).
    sudo perf record -C 2 -k CLOCK_MONOTONIC -o spikes.perf.data \\
        -e irq:irq_handler_entry,irq:softirq_entry \\
        -e irq_vectors:local_timer_entry,irq_vectors:reschedule_entry \\
        -e irq_vectors:call_function_entry,irq_vectors:call_function_single_entry \\
        -e irq_vectors:irq_work_entry,irq_vectors:thermal_apic_entry \\
        -e sched:sched_switch,exceptions:page_fault_user,exceptions:page_fault_kernel,tlb:tlb_flush \\
        -e compaction:mm_compaction_begin,vmscan:mm_vmscan_direct_reclaim_begin -- sleep 60
    # 2. meanwhile, in another shell
    taskset -c 2 ./orderbook --spikes spikes.csv
    # 3. dump and match
    sudo perf script -i spikes.perf.data --ns -F time,event,trace > spikes.trace
    scripts/match_spikes.py spikes.csv spikes.trace

For every spike it lists the kernel events whose timestamp falls inside the message's timed
window (plus a little slack for timestamp skew). A spike with no event in its window was not
an interrupt, fault or context switch: look at your own code or at SMIs (perf stat -e msr/smi/).

usage: scripts/match_spikes.py spikes.csv spikes.trace [--slack-us 2] [--top 40]
"""
import argparse, bisect, collections, csv, re

EVENT = re.compile(r"^\s*(\d+\.\d+):\s+([\w.-]+:[\w.-]+):\s*(.*)$")


def load_events(path):
    """[(time_s, event, detail)] sorted by time; *_exit events are dropped (the entry is enough)."""
    events = []
    for line in open(path):
        m = EVENT.match(line)
        if m and not m.group(2).endswith("_exit"):
            events.append((float(m.group(1)), m.group(2), m.group(3).strip()))
    events.sort()
    return events


def label(event, detail):
    """Short name for summaries: irq handlers and softirqs keep their name/vector."""
    if event == "irq:irq_handler_entry":
        m = re.search(r"name=(\S+)", detail)
        return f"irq {m.group(1)}" if m else event
    if event == "irq:softirq_entry":
        m = re.search(r"action=(\S+)", detail)
        return f"softirq {m.group(1)}" if m else event
    if event == "sched:sched_switch":
        m = re.search(r"next_comm=(\S+)", detail)
        return f"switch -> {m.group(1)}" if m else event
    return event.split(":", 1)[-1]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("spikes")
    ap.add_argument("trace")
    ap.add_argument("--slack-us", type=float, default=2.0)
    ap.add_argument("--top", type=int, default=40)
    args = ap.parse_args()

    spikes = list(csv.DictReader(open(args.spikes)))
    events = load_events(args.trace)
    if not spikes or not events:
        raise SystemExit(f"{len(spikes)} spikes, {len(events)} trace events: nothing to match")
    times = [e[0] for e in events]
    slack = args.slack_us / 1e6

    t0, t1 = float(spikes[0]["start_s"]), float(spikes[-1]["end_s"])
    if times[0] > t0 or times[-1] < t1:
        print(f"warning: trace covers {times[0]:.3f}-{times[-1]:.3f} s but spikes span {t0:.3f}-{t1:.3f} s; "
              "start perf before the benchmark and stop it after\n")

    matched = []
    for s in spikes:
        lo = bisect.bisect_left(times, float(s["start_s"]) - slack)
        hi = bisect.bisect_right(times, float(s["end_s"]) + slack)
        matched.append((s, [label(e, d) for _, e, d in events[lo:hi]]))

    with_events = [m for m in matched if m[1]]
    print(f"{len(spikes)} spikes, {len(with_events)} ({100 * len(with_events) / len(spikes):.0f}%) "
          f"with at least one kernel event in their window (±{args.slack_us:g} µs)\n")

    causes = collections.Counter()
    for _, labels in with_events:
        causes.update(set(labels))
    print("spikes containing each event (a spike can count under several):")
    for name, n in causes.most_common(20):
        print(f"  {n:7d}  {name}")

    for title, group in (("with events", with_events), ("without events", [m for m in matched if not m[1]])):
        durations = sorted(float(s["duration_ns"]) for s, _ in group)
        if durations:
            print(f"\nspikes {title}: {len(durations)}, median {durations[len(durations) // 2] / 1e3:.1f} µs, "
                  f"max {durations[-1] / 1e3:.1f} µs")

    by_type = collections.Counter(s["type"] for s, labels in matched if not labels)
    if by_type:
        print("spikes without events, by message type:", ", ".join(f"{t}={n}" for t, n in by_type.most_common()))

    print(f"\nslowest {args.top}:")
    print(f"  {'µs':>9}  {'index':>10}  type  {'locate':>6}  events in window")
    for s, labels in sorted(matched, key=lambda m: -float(m[0]["duration_ns"]))[:args.top]:
        summary = ", ".join(f"{n}× {k}" if n > 1 else k for k, n in collections.Counter(labels).most_common()) or "—"
        print(f"  {float(s['duration_ns']) / 1e3:9.1f}  {s['index']:>10}  {s['type']:^4}  {s['locate']:>6}  {summary}")


if __name__ == "__main__":
    main()
