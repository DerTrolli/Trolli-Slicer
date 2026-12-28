#!/bin/bash
# pause my own series between two runs, try the new tools in their own folder, go on
cd ~/lab/build/snapmaker-orca; P=$(pgrep -u $USER -f "python3 grid_run.py . original" | head -1); [ -n "$P" ] || { echo no series; exit 1; }
trap 'kill -CONT $P; echo resumed $(date +%T)' EXIT
kill -STOP $P; echo paused $(date +%T) pid $P
for i in $(seq 200); do podman ps --format '{{.Names}}' | grep -q "^grid-$P$" || break; sleep 1; done; echo free $(date +%T)
cd showtest; mkdir -p before3; mv peek/g-0-1-standard-orca-* before3/; cp ../show/stamp.so .; for x in grid set proj; do [ -e $x ] || ln -s ../show/$x $x; done; cp ../show/{grid_run,run,peek}.py .
timeout 60 python3 peek.py . orca 8,1 "^g-0-1-standard$" 60
