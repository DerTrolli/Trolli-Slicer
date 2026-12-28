#!/bin/bash
# slice1.sh <name>: one variant in a container of its own (own /tmp), 0.3.5 files read-only from the finished build
B=~/lab/build/snapmaker-orca; n=$1; mkdir -p $B/slicetest/out/$n; t=$SECONDS
nice -n 10 podman run --rm --name orca-slice-$n --privileged --network=none --cpus=3 --memory=5g -v $B/slicetest:/st -v $B/check/bd-035:/bd-ro:ro ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 bash -c "
 mkdir /bd && cp -a /bd-ro/metadata /bd-ro/var /bd/ 2>/dev/null; ln -s /bd-ro/files /bd/files 2>/dev/null
 [ -d /bd/files ] || exit 9
 flatpak build --filesystem=/st --env=LC_ALL=C.UTF-8 /bd-ro /app/bin/snapmaker-orca --datadir /tmp/d --slice 0 --outputdir /st/out/$n --debug 3 /st/proj/$n.3mf" > $B/slicetest/out/$n/log.txt 2>&1
echo "$n: exit $? in $((SECONDS-t)) s, $(ls -la $B/slicetest/out/$n/*.gcode 2>/dev/null | awk '{print $5}') bytes"
