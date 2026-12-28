#!/bin/bash
# start.sh <build folder> <project or ""> : (re)starts the rig with fresh settings
cd ~/lab/build/snapmaker-orca; touch check/gui/quit; for i in 1 2 3 4 5 6 7 8 9 10; do [ -z "$(podman ps -q --filter name=orca-gui)" ] && break; sleep 1; done; [ -n "$(podman ps -q --filter name=orca-gui)" ] && podman stop -t 2 orca-gui >/dev/null
[ "$3" = keep ] || { rm -rf check/gui/data; cp -a check/gui/data-orig check/gui/data; }
podman run -d --rm --name orca-gui --privileged --network=none --cpus=4 --memory=6g -e ENTRY="$ENTRY" -e FILE="${2:+/g/$2}" -v "$PWD/check/gui":/g -v "$PWD/$1":/app-build:ro ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 bash /g/rig.sh >/dev/null
for i in $(seq 40); do sleep 1; ps -eo args | grep -q "[s]napmaker-orca --datadir" && [ $i -gt ${WAIT:-22} ] && break; done; tail -2 check/gui/app.log | cut -c1-300
