#!/bin/bash
# Runs inside the systemd scope of one solver run (started by run_one.sh): times the run and
# reads the counters of the scope and of the run's own CPUs.
#
#   run_inner.sh <kill_after_s> <tmp dir> <cpus> <command...>
#
# Writes <tmp>/cgroup (the scope's cgroup directory, for the sampler in run_one.sh) and
# <tmp>/stats: exit code, start, end, pids.peak, memory.peak, busy ticks of the run's CPUs
# before and after, CPU time of the scope in microseconds, 1-minute load before and after.
# A counter the kernel does not have is written as -1.
KILL_AFTER="$1" TMP="$2" CPUS="$3"; shift 3
cg=/sys/fs/cgroup$(cut -d: -f3 /proc/self/cgroup)
echo "$cg" >"$TMP/cgroup"
busy() {   # user + nice + system + irq + softirq + steal ticks, summed over the run's CPUs
  awk -v list=",$CPUS," '$1 ~ /^cpu[0-9]+$/ && index(list, "," substr($1, 4) ",") { s += $2 + $3 + $4 + $7 + $8 + $9 } END { print s + 0 }' /proc/stat
}
load1() { cut -d' ' -f1 /proc/loadavg; }
b0=$(busy); l0=$(load1)
start=$(date +%s.%N)
timeout --signal=TERM --kill-after=2 "$KILL_AFTER" "$@" >"$TMP/stdout.log" 2>"$TMP/stderr.log"
rc=$?
end=$(date +%s.%N)
b1=$(busy); l1=$(load1)
use=$(awk '$1 == "usage_usec" { print $2 }' "$cg/cpu.stat" 2>/dev/null); use=${use:--1}
echo "$rc $start $end $(cat "$cg/pids.peak" 2>/dev/null || echo -1) $(cat "$cg/memory.peak" 2>/dev/null || echo -1) $b0 $b1 $use $l0 $l1" >"$TMP/stats"
