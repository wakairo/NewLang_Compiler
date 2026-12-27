#!/usr/bin/env bash
# Every 20 seconds: the time, the load, the running crash handlers, the stall times of the kernel,
# the CPU counters (the 8th is steal), the free memory, and the 6 busiest processes.
while :; do
    echo "MACHINE $(date -u +%T) load $(cut -d' ' -f1-3 /proc/loadavg) crash handlers $(pgrep -c '^(apport|systemd-coredum)')"
    for kind in cpu io memory; do
        if test -r "/proc/pressure/$kind"; then sed "s/^/  $kind /" "/proc/pressure/$kind"; fi
    done
    head -n 1 /proc/stat | sed 's/^/  /'
    grep -E '^(MemAvailable|SwapFree|Dirty|Writeback):' /proc/meminfo | tr -s ' \n' ' '
    echo
    top -b -n 2 -d 1 -w 160 | awk '/^top/ {n++} n == 2 && /^ *[0-9]/ && shown++ < 6 {print "  " $0}'
    sleep 19
done
