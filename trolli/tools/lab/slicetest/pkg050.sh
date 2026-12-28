#!/bin/bash
# pkg050.sh: slices with the finished 0.5.0 package (build-dir), results in out-pkg050, compared with the tested build (out-merged) and 0.4.0
cd ~/lab/build/snapmaker-orca/slicetest; B=$HOME/lab/build/snapmaker-orca
s(){ n=$1; mkdir -p out-pkg050/$n; nice -n 10 podman run --rm --name orca-pkg-$n --privileged --network=none --cpus=3 --memory=5g -v $B/slicetest:/st -v $B/build-dir:/bd-ro:ro ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 flatpak build --filesystem=/st --env=LC_ALL=C.UTF-8 /bd-ro /app/bin/snapmaker-orca --datadir /tmp/d --slice 0 --outputdir /st/out-pkg050/$n --debug 3 /st/proj/$n.3mf > out-pkg050/$n/log.txt 2>&1; echo "$n exit $?"; }
export -f s; export B
nc(){ grep -vE "^;" "$1"; }
P="x-plain base x-lying x-flat k-own h-1wall k-benchyp mybenchies all-base all-win tops-base-a7 tower-bcross bridge-win-a zshift-four zshift-benchy vy-cyl vy-benchy vy-tree vy-scarf"
echo $P | xargs -n1 -P3 bash -c "s \$0" 
for p in $P; do a=out-merged/$p/plate_1.gcode; b=out-pkg050/$p/plate_1.gcode; [ -s $a ] && [ -s $b ] || { echo "$p MISSING"; continue; }; cmp -s <(nc $a) <(nc $b) && echo "$p identical, $(wc -l < $b) lines" || echo "$p DIFFERENT $(diff <(nc $a) <(nc $b) | grep -c "^[<>]")"; done
for p in vy-cyl vy-benchy vy-tree vy-scarf; do cmp -s <(nc out/$p/plate_1.gcode) <(nc out-pkg050/$p/plate_1.gcode) && echo "$p same as 0.4.0" || echo "$p DIFFERS from 0.4.0"; done
