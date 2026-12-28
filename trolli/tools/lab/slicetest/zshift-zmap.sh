#!/bin/bash
# zshift-zmap.sh [build] files...: height map check and gcheck
cd ~/lab/build/snapmaker-orca/slicetest; I=ghcr.io/flathub-infra/flatpak-github-actions:gnome-49
run(){ podman run --rm --name wp-zshift-zmap-$$ --network=none --cpus=3 --memory=2g -v "$PWD":/w -w /w $I bash -c "$1"; }
[ "$1" = build ] && { run "g++ -O2 -std=c++17 -Wall zshift-zmap.cpp -o zshift-zmap"; shift; }
run "for f in $*; do (./zshift-zmap \$f; ./zshift-zmap \$f 0.5 1000 | tail -1; ./gcheck \$f) > /tmp/\$(echo \$f | tr / _).t & done; wait; cat /tmp/*.t"
