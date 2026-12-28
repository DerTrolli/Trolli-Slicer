#!/bin/bash
# tests.sh <tag> [part of a name]: original print tests of a version
cd $HOME/lab/build/snapmaker-orca
nice -n 10 podman run --rm --privileged --network=none --memory=8g -v $PWD:/work ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 bash -c "flatpak build --bind-mount=/run/build/Snapmaker_Orca=/work/wp/flame --filesystem=/work /work/check/app /work/flame/bin/pt-$1 \"$2\"" > flame/tests.$1.txt 2>&1; echo "exit $?" >> flame/tests.$1.txt
