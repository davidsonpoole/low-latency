#!/bin/bash

echo 1 | sudo tee /proc/sys/kernel/perf_event_paranoid
echo 1 | sudo tee /sys/devices/system/cpu/intel_pstate/no_turbo
echo performance | sudo tee /sys/devices/system/cpu/cpu2/cpufreq/scaling_governor
echo always | sudo tee /sys/kernel/mm/transparent_hugepage/defrag
