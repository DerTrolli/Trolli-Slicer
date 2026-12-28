#!/bin/bash
# win.sh <tag> <project in check/gui> [keep]: window of flame/bin/<tag> on the invisible screen of the server; keep = settings of the last run stay
B=$HOME/lab/build/snapmaker-orca; cd $B; G=check/gui-win; t=$1; mkdir -p $G; S=/run/build/Snapmaker_Orca
for f in rig.sh spawn mock_moonraker.py xt.py; do cp check/gui-050/$f $G/; done
cp flame/xt-slow.py $G/xt.py
[ "$3" = keep ] || { rm -rf $G/data; cp -a check/gui-050/data-u1 $G/data; }
cp check/gui/$2 $G/p.3mf
sed -i "s#^exec flatpak build #exec flatpak build --env=LD_PRELOAD=/work/flame/trim.so --bind-mount=$S=/work/wp/flame --bind-mount=/app/share/Snapmaker_Orca=/work/wp/flame/resources #" $G/rig.sh
rm -f $G/quit
podman run -d --rm --name win-$t --privileged --network=none --memory=5g --memory-swap=5g -e FILE=/g/p.3mf -e ENTRY=/work/flame/bin/$t -v $PWD/$G:/g -v $PWD:/work -v $PWD/build-dir:/app-build:ro ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 taskset -c 0-7 bash /g/rig.sh
