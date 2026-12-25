#!/bin/bash
# sl.sh <stock|ours> <name>: one project in a container of its own
B=~/lab/build/snapmaker-orca; v=$1; n=$2; D=$B/slicetest/cmp; mkdir -p $D/rep/$v-$n; t=$SECONDS
[ $v = stock ] && R=$B/slicetest/stock || R=$D/ours040
nice -n 10 podman run --rm --name orca-cmp-r-$v-$n --privileged --network=none --cpus=3 --memory=5g -v $D:/st -v $R:/bd-ro:ro ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 bash -c "flatpak build --filesystem=/st --env=LC_ALL=C.UTF-8 /bd-ro /app/bin/snapmaker-orca --datadir /tmp/d --slice 0 --outputdir /st/rep/$v-$n --debug 3 /st/proj/$n.3mf" > $D/rep/$v-$n/log.txt 2>&1
echo "$v $n: exit $? in $((SECONDS-t)) s, $(ls -la $D/rep/$v-$n/*.gcode 2>/dev/null | awk '{print $5}') bytes"
