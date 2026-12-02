#!/bin/bash

echo 1 | sudo tee /proc/sys/kernel/perf_event_paranoid
echo 1 | sudo tee /sys/devices/system/cpu/intel_pstate/no_turbo
echo performance | sudo tee /sys/devices/system/cpu/cpu2/cpufreq/scaling_governor
echo always | sudo tee /sys/kernel/mm/transparent_hugepage/defrag

## for initializing kernel isolcpus settings
echo bb | sudo tee /sys/devices/virtual/workqueue/cpumask # remove kernel work queues on CPUs 2 and 6 (isolated core)
sudo sysctl -w vm.stat_interval=120 # reduce kernel CPU counter interval
sudo sysctl -w vm.compact_unevictable_allowed=0 # compaction leaves mlock'd pages where they are

## disk holding data/: big readahead and no I/O scheduler, so reading the ITCH file needs fewer
## requests and doesn't wake kblockd workers on the isolated core
disk=nvme0n1
echo 4096 | sudo tee /sys/block/$disk/queue/read_ahead_kb # 4 MB readahead (default 128 KB)
echo none | sudo tee /sys/block/$disk/queue/scheduler # dispatch straight to NVMe queues (default mq-deadline)

## Verify everything above (and the isolated boot entry) is in effect. Boot settings come
## from scripts/arch-isolated.conf installed as a systemd-boot entry.
missing=0
warn() { echo "WARN: $*" >&2; missing=$((missing + 1)); }
expect() { [[ "$2" == "$3" ]] || warn "$1 is '$2', expected '$3'"; } # expect <what> <actual> <wanted>
mask() { printf '%x' "$((16#$(tr -d ',\n' < "$1")))"; } # hex CPU mask without commas or leading zeros

# boot parameters
expect "isolated CPUs (isolcpus)" "$(cat /sys/devices/system/cpu/isolated)" "2,6"
expect "nohz_full CPUs" "$(cat /sys/devices/system/cpu/nohz_full)" "2,6"
grep -qE '(^| )rcu_nocbs=2,6( |$)' /proc/cmdline || warn "rcu_nocbs=2,6 is not on the kernel command line"
expect "default IRQ affinity (irqaffinity)" "$(mask /proc/irq/default_smp_affinity)" "bb"
expect "kernel.nmi_watchdog" "$(cat /proc/sys/kernel/nmi_watchdog)" "0"
if ((missing)); then
    cat >&2 <<'HINT'
HINT: boot parameters missing. Install the isolated boot entry and boot it once
      (a normal reboot afterwards returns to the default entry):
        sudo cp scripts/arch-isolated.conf /boot/loader/entries/
        sudo bootctl set-oneshot arch-isolated.conf && sudo reboot
HINT
fi

# runtime settings
expect "kernel.perf_event_paranoid" "$(cat /proc/sys/kernel/perf_event_paranoid)" "1"
expect "intel_pstate no_turbo" "$(cat /sys/devices/system/cpu/intel_pstate/no_turbo)" "1"
expect "cpu2 scaling_governor" "$(cat /sys/devices/system/cpu/cpu2/cpufreq/scaling_governor)" "performance"
expect "workqueue cpumask" "$(mask /sys/devices/virtual/workqueue/cpumask)" "bb"
expect "vm.stat_interval" "$(cat /proc/sys/vm/stat_interval)" "120"
expect "vm.compact_unevictable_allowed" "$(cat /proc/sys/vm/compact_unevictable_allowed)" "0"
expect "$disk read_ahead_kb" "$(cat /sys/block/$disk/queue/read_ahead_kb)" "4096"
expect "$disk scheduler" "$(sed -E 's/.*\[(.*)\].*/\1/' /sys/block/$disk/queue/scheduler)" "none" # active one is in [ ]

if ((missing)); then
    echo "WARN: $missing setting(s) not in effect; results won't be comparable with isolated runs" >&2
else
    echo "All isolation settings in effect"
fi
