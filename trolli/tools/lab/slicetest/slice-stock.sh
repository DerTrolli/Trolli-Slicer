B=~/lab/build/snapmaker-orca; n=$1
nice -n 10 podman run --rm --name orca-slice-stock-$n --privileged --network=none --cpus=4 --memory=5g -v $B/slicetest:/st ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 bash -c "flatpak build --filesystem=/st --env=LC_ALL=C.UTF-8 /st/stock /app/bin/snapmaker-orca --datadir /tmp/d --slice 0 --outputdir /st/out/stock-$n --debug 3 /st/proj/$n.3mf" > $B/slicetest/out/stock-$n/log.txt 2>&1
echo "stock $n: exit $? $(ls -la $B/slicetest/out/stock-$n/*.gcode 2>/dev/null | awk "{print \$5}")"
