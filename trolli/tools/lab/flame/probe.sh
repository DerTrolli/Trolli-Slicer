#!/bin/bash
# probe.sh <project> <from> <to> [at once] [tag]: many slices, keeps only the checksums of every step
cd $HOME/lab/build/snapmaker-orca; export p=$1 T=${5:-probe}; mkdir -p flame/probe/$p
one(){ k=$1; mkdir -p flame/probe/out-$p-$k; S=/run/build/Snapmaker_Orca; nice -n 5 podman run --rm --name probe-$p-$k --privileged --network=none --memory=6g --memory-swap=6g -v $PWD:/work ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 bash -c "flatpak build --bind-mount=$S=/work/wp/flame --bind-mount=/app/share/Snapmaker_Orca=/work/wp/flame/resources --filesystem=/work --env=LC_ALL=C.UTF-8 --env=TROLLI_PROBE=1 /work/build-dir /work/flame/bin/$T --datadir /tmp/d --outputdir /work/flame/probe/out-$p-$k --slice 0 --debug 1 /work/slicetest/proj/$p.3mf" 2>&1 | grep -a "^PROBE" > flame/probe/$p/$k; python3 -I flame/gc.py flame/probe/out-$p-$k/plate_1.gcode >> flame/probe/$p/$k; rm -rf flame/probe/out-$p-$k; }
export -f one; seq $2 $3 | xargs -P${4:-4} -I{} bash -c "one {}"
python3 -I flame/probe.py $p
