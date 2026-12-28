#!/bin/bash
# pt.sh <program in flame/bin> <name>: preview tables of some G-codes as text
cd $HOME/lab/build/snapmaker-orca
for i in mybenchies base vy-benchy e-notower zshift-chk-spiral x-bambu x-lying x-plain; do nice -n 10 podman run --rm --privileged --network=none --memory=6g -v $PWD:/work ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 bash -c "flatpak build --bind-mount=/run/build/Snapmaker_Orca=/work/wp/flame --filesystem=/work /work/check/app /work/flame/bin/$1 /work/flame/step/ram1/$i/plate_1.gcode > /work/flame/$2.$i.txt"; echo "$i $(wc -l < flame/$2.$i.txt) lines, arcs $(grep -cE "^G[23] " flame/step/ram1/$i/plate_1.gcode)"; done
