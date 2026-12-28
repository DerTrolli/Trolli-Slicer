#!/bin/bash
# tower-gcheck.sh <gcode>...: gcheck in the container (package tower)
cd ~/lab/build/snapmaker-orca; podman run --rm --network=none --cpus=3 --memory=3g -v "$PWD/slicetest":/w:ro -w /w ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 bash check-all.sh "$@"
