#!/bin/bash
# rt.sh <tag> <projects>: load and save with this version
cd $HOME/lab/build/snapmaker-orca; S=/run/build/Snapmaker_Orca
for p in $2; do rm -rf flame/rt/$1-$p; mkdir -p flame/rt/$1-$p; podman run --rm --privileged --network=none --memory=8g -v $PWD:/work ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 bash -c "flatpak build --bind-mount=$S=/work/wp/flame --bind-mount=/app/share/Snapmaker_Orca=/work/wp/flame/resources --filesystem=/work --env=LC_ALL=C.UTF-8 /work/build-dir /work/flame/bin/$1 --datadir /tmp/d --outputdir /work/flame/rt/$1-$p --export-3mf out.3mf /work/slicetest/proj/$p.3mf" > flame/rt/$1-$p/log 2>&1; done
