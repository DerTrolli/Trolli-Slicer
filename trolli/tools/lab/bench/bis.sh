#!/bin/bash
cd ~/lab/build/snapmaker-orca; BP=$(pgrep -f "^python3 bench/bench.py" | head -1); [ -n "$BP" ] && kill -STOP $BP; trap '[ -n "$BP" ] && kill -CONT $BP' EXIT
while [ -n "$(podman ps -q --filter name=bench-run)" ]; do sleep 1; done
IMG=ghcr.io/flathub-infra/flatpak-github-actions:gnome-49; SRC=/run/build/Snapmaker_Orca
s(){ o=bench/bis/$1/$2; mkdir -p $o; podman run --rm --privileged --network=none --memory=4g -v $PWD:/work $IMG flatpak build --bind-mount=$SRC=/work/wp/flame --bind-mount=/app/share/Snapmaker_Orca=/work/wp/flame/resources --filesystem=/work --env=LC_ALL=C.UTF-8 /work/build-dir-050 taskset -c $3 /work/flame/bin/$1 --datadir /tmp/d --slice 0 --outputdir /work/$o /work/slicetest/proj/$2.3mf > $o/log.txt 2>&1; }
i=0; for t in $(ls -tr flame/bin); do for p in pnt-auto pnt-manual sty-vy-slim; do s $t $p $((i%16)) & i=$((i+1)); [ $((i%16)) = 0 ] && wait $(jobs -p); done; done; wait $(jobs -p)
ls -tr flame/bin | tr '\n' ' '; echo; ls bench/bis/*/*/plate_1.gcode | xargs -P12 -n1 python3 bench/sup.py | sort -t/ -k3
