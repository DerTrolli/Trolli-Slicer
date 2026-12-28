#!/bin/bash
# one round: header tests + test program with the changed GCode.cpp + slices
cd ~/lab/build/snapmaker-orca; IMG=ghcr.io/flathub-infra/flatpak-github-actions:gnome-49
(podman run --rm --name orca-check --privileged --cpus=3 --memory=8g -v "$PWD":/work -w /work $IMG bash -c "flatpak build --bind-mount=/run/build/Snapmaker_Orca=/work/check/src --filesystem=/work check/app bash /work/check/check3.sh" | sed -n "/== lp/,/exit/p" | cut -c1-300) &
podman run --rm --name orca-check2 --privileged --cpus=5 --memory=10g -v "$PWD":/work -w /work $IMG bash -c "flatpak build --bind-mount=/run/build/Snapmaker_Orca=/work/check/src --filesystem=/work check/app bash /work/check/st_build.sh GCode.cpp" | tail -1 | cut -c1-300
cd slicetest; for n in base x-lying B-base x-arachne; do ./slice2.sh new $n | grep -v warning & done; wait
