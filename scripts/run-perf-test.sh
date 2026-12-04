#!/bin/bash
# Interleaved A/B runs: every build once per round, so heat and background noise
# hit each build equally. Usage: [ROUNDS=n] scripts/run-perf-test.sh [build...] > stats/stats-<date>-<name>.txt 2>&1

set -euo pipefail

# Builds are named relative to the repo root, so run from there wherever we're called from.
cd "$(dirname "$0")/.."

builds=(./orderbook_levelSize512 ./orderbook_orderMap32M)
#builds=(./orderbook_prefetch)
rounds=${ROUNDS:-5}
(($#)) && builds=("$@")   # builds on the command line replace the list above
events=cycles,instructions,branch-misses,L1-dcache-load-misses,LLC-load-misses,dTLB-load-misses

for build in "${builds[@]}"; do
    [[ -x "$build" ]] || { echo "missing build: $build" >&2; exit 1; }
done

# Plain event names count user + kernel only when paranoid <= 1; at 2 perf silently
# switches to user-only (:u), which would make these runs incomparable with earlier ones.
if (( $(cat /proc/sys/kernel/perf_event_paranoid) > 1 )); then
    echo "perf_event_paranoid > 1: run scripts/setup_experiments.sh first" >&2
    exit 1
fi

for ((round = 1; round <= rounds; round++)); do
    for build in "${builds[@]}"; do
        echo "Build: $build (round $round) $(date '+%F %T')"
        scripts/compactPages.sh > /dev/null
        GLIBC_TUNABLES=glibc.malloc.hugetlb=1 perf stat -e "$events" \
            taskset -c 2 "$build" --book price-level
    done
done
