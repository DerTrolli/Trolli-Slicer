#!/bin/bash
# ana.sh <tag>...: evaluates recordings, several at once
B=$HOME/lab/build/snapmaker-orca
one(){ podman run --rm --privileged --network=none --memory=8g -v $B:/work ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 flatpak build --filesystem=/work --env=EXE=/work/state/build/Snapmaker_Orca-43/build_flatpak/src/snapmaker-orca --env=MEAN=${MEAN:-262144} --env=LC_ALL=C.UTF-8 /work/build-dir python3 -I /work/flame/ana.py /work/${1#$B/} 2>&1 | tail -4; }
export -f one; export B MEAN
for t in "$@"; do ls -d $B/flame/out/$t/*.[0-9]*/; done | sed 's,/$,,' | xargs -P4 -I{} bash -c 'one {}'
