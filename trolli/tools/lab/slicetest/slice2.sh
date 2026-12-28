#!/bin/bash
# slice2.sh <old|new> <name>: slices slicetest/proj/<name>.3mf with the test program
B=~/lab/build/snapmaker-orca; v=$1; n=$2; mkdir -p $B/slicetest/out/$v-$n; t=$SECONDS
nice -n 10 podman run --rm --name orca-slice-$v-$n --privileged --network=none --cpus=3 --memory=6g -v $B/slicetest:/st -v $B/check/stobj:/x:ro -v $B/check/bd-035:/bd-ro:ro ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 bash -c "
 flatpak build --filesystem=/st --filesystem=/x --env=LC_ALL=C.UTF-8 /bd-ro /x/slice_$v /st/proj/$n.3mf /st/out/$v-$n/plate_1.gcode" > $B/slicetest/out/$v-$n/log.txt 2>&1
echo "$v $n: exit $? in $((SECONDS-t)) s, $(stat -c %s $B/slicetest/out/$v-$n/plate_1.gcode 2>/dev/null) bytes"; tail -2 $B/slicetest/out/$v-$n/log.txt | cut -c1-300
