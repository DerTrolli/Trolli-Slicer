#!/bin/bash
# run.sh <tag> <project.3mf in slicetest/proj> <cpu ms> <heap mean> [cores list] [extra env]: one slice without a window under the recorder
B=$HOME/lab/build/snapmaker-orca; t=$1; p=$2; o=$B/flame/out/$t; mkdir -p "$o"; cores=${5:-0-7}
PRE=""; [ "$3$4" != 00 ] && PRE="--env=LD_PRELOAD=/work/flame/prof2.so --env=PROF_OUT=/work/flame/out/$t --env=PROF_CPU=$3 --env=PROF_HEAP=$4 --env=PROF_ONLY=snapmaker-orca"
nice -n 5 podman run --rm --name flame-$t --privileged --network=none --memory=16g --memory-swap=16g -v $B:/work ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 bash -c "taskset -c $cores flatpak build --filesystem=/work --env=LC_ALL=C.UTF-8 $PRE $6 /work/build-dir-new bash -c 'time /app/bin/snapmaker-orca --datadir /tmp/d --slice 0 --outputdir /work/flame/out/$t --debug 3 /work/slicetest/proj/$p.3mf'; cat /sys/fs/cgroup/memory.peak; grep usage_usec /sys/fs/cgroup/cpu.stat" > $o/log.txt 2>&1
echo "$t exit $? $(grep -E '^(real|user|sys)' $o/log.txt | tr '\n\t' '  ') peak/cpu: $(tail -2 $o/log.txt | tr '\n' ' ') $(grep -vE '^;' $o/plate_1.gcode | md5sum | cut -c1-8)"
