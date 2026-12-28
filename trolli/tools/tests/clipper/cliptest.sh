#!/bin/bash
# compares the polygon library of the source folder with the one kept in cliptest/ref: cliptest.sh <source folder> <random cases> <seed> [stl]; EXTRA = compiler options
S=$1; shift; D=$(dirname "$(readlink -f "$0")"); cp "$S"/deps_src/clipper/clipper.{hpp,cpp} "$D/cliptest/new/"
exec nice -n 15 flatpak run --user --devel --command=bash --nosocket=x11 --nosocket=wayland --filesystem="$D" --filesystem="$(dirname "$D")/build-dir/files":ro --filesystem="$(readlink -f "$S")":ro --unshare=network --env=EXTRA="$EXTRA" org.gnome.Sdk//49 -c '
D=$1; S=$2; shift 2; mkdir -p /tmp/w; ln -sfn "$D/cliptest" /tmp/w/c; ln -sfn "$D/inc" /tmp/w/inc; ln -sfn "$S" /tmp/w/src; ln -sfn "'"$(dirname "$D")"'/build-dir/files" /tmp/w/b; cd /tmp/w/c
F="-std=gnu++20 -O3 -DNDEBUG -I/tmp/w/c -I/tmp/w/src/deps_src -I/tmp/w/src/src -isystem /tmp/w/inc -isystem /tmp/w/src/deps_src/eigen $EXTRA"
for f in r n main; do c++ $F -c $f.cpp -o $f.o 2>$f.txt & done; wait; grep -h -m8 "error" *.txt; c++ $EXTRA main.o r.o n.o -o t $(ls /tmp/w/b/lib/libtbb*.a /tmp/w/b/lib64/libtbb*.a 2>/dev/null) -lpthread -ldl 2>&1 | tail -5; taskset -c 6 ./t "$@"' _ "$D" "$(readlink -f "$S")" "$@"
