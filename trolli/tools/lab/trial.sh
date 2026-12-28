#!/bin/bash
# pause my own series between two runs, try the new tools in their own folder, go on
cd ~/lab/build/snapmaker-orca; P=$(pgrep -u $USER -f "python3 grid_run.py . original" | head -1); [ -n "$P" ] || { echo no series; exit 1; }
trap 'kill -CONT $P; echo resumed $(date +%T)' EXIT
kill -STOP $P; echo paused $(date +%T) pid $P
for i in $(seq 200); do podman ps --format '{{.Names}}' | grep -q "^grid-$P$" || break; sleep 1; done; echo free $(date +%T)
mkdir -p showtest; cd showtest; for x in grid set proj; do [ -e $x ] || ln -s ../show/$x $x; done; cp ../show/{grid_run,run,peek}.py .
timeout 60 python3 grid_run.py . original,trolli,orca,bambu,prusa,cura 8 1 "^g-0-1-standard$" 60
timeout 40 python3 run.py . original=slicetest/stock,0.5.2=build-dir 1 0-7 "^a-gears-4$" 60
timeout 150 python3 peek.py . original,trolli,orca,bambu,prusa,cura 8,1 "^g-0-1-standard$" 60
