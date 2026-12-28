#!/bin/bash
# tower-old.sh <project>...: slice with 0.4.0 (cmp/ours040) into out-tower/old-<project>, for comparisons of package tower
B=~/lab/build/snapmaker-orca; cd $B/slicetest
for p in "$@"; do o=out-tower/old-$p; mkdir -p $o
nice -n 10 podman run --rm --name wp-tower-old-$$ --privileged --network=none --cpus=2 --memory=4g -v $B:/work:ro -v $B/slicetest/$o:/o -v $B/slicetest/cmp/ours040:/bd-ro:ro ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 bash -c "flatpak build --filesystem=/work --filesystem=/o --env=LC_ALL=C.UTF-8 /bd-ro /app/bin/snapmaker-orca --datadir /tmp/d --slice 0 --outputdir /o --debug 3 /work/slicetest/proj/$p.3mf" > $o/log.txt 2>&1; echo "old $p: exit $?, $(ls $o/*.gcode 2>/dev/null | wc -l) files"; done
