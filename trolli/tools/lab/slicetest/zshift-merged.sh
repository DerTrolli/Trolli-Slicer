#!/usr/bin/env bash
# Work packages of the next version: every package has its own copy of source + compiled objects.
#   wp.sh new <name>                 copy of the last full build (wp/<name>)
#   wp.sh build <name> [target]      incremental compile (one at a time on this machine; log: wp/<name>.log)
#   wp.sh test <name> [filter]       run the test program trolli_gradient_tests
#   wp.sh slice <name> <project> [k=v ...]   slicetest/proj/<project>.3mf -> slicetest/out-<name>/<project>/plate_1.gcode
#   wp.sh objs <name> <dir> <file.cpp> ...   only compile these files, e.g. objs tower src/libslic3r GCode.cpp GCode/WipeTower2.cpp (fast check)
set -uo pipefail
B=$HOME/lab/build/snapmaker-orca; IMG=ghcr.io/flathub-infra/flatpak-github-actions:gnome-49; c=$1; n=$2; shift 2
[[ $n =~ ^[a-z0-9]+$ ]] || { echo "bad name"; exit 2; }
SRC=/run/build/Snapmaker_Orca
box(){ nice -n 10 podman run --rm --name "wp-$n-$c-$$" --privileged --network=none --cpus="$1" --memory="$2" --memory-swap="$2" -v "$B":/work -w /work "$IMG" bash -c "$3"; }
# two places for slices and single files, so that memory stays under the limit
slot(){ while :; do for i in 1 2; do exec 8>"$B/wp/.slot$i"; flock -n 8 && return; done; sleep 2; done; }
case $c in
objs) d=$1; shift; slot; box 3 4g "flatpak build --bind-mount=$SRC=/work/wp/merged --filesystem=/work --env=CCACHE_DIR=/work/state/ccache check/app bash -c 'cd $SRC/build_flatpak/$d && nice -n 10 make -j2 $(printf "%s.o " "$@")'" > "$B/wp/$n.objs.log" 2>&1; echo "exit $?"; grep -E " error: |No rule|note: " "$B/wp/$n.objs.log" | cut -c1-300 | head -40;;
new) until [ -f "$B/wp/base.ok" ]; do sleep 5; done; mkdir -p "$B/wp"; [ -e "$B/wp/$n" ] && { echo exists; exit 1; }; cp -a --reflink=auto "$B/${BASEDIR:-wp/base}" "$B/wp/$n"; echo ok;;
build) t=${1:-Snapmaker_Orca}; exec 9>"$B/wp/.lock"; echo "waiting for the compiler"; flock 9; s=$SECONDS
  for j in 6 3 2; do
  box 10 18g "flatpak build --bind-mount=$SRC=/work/wp/merged --filesystem=/work --env=CCACHE_DIR=/work/state/ccache --env=CCACHE_MAXSIZE=20G check/app bash -c 'cd $SRC/build_flatpak && export CXXFLAGS=-std=gnu++20 && cmake .. >/dev/null && nice -n 10 cmake --build . --target $t -j$j -- -k'" > "$B/wp/$n.log" 2>&1; r=$?
    [ $r = 0 ] && break; grep -q "Killed signal" "$B/wp/$n.log" || break; echo "out of memory with $j jobs, going on with fewer"
  done
  echo "exit $r after $((SECONDS-s)) s"; grep -nE " error: |undefined reference|Killed|ld returned" "$B/wp/$n.log" | cut -c1-400 | head -40; exit $r;;
test) slot; box 3 4g "flatpak build --bind-mount=$SRC=/work/wp/merged --filesystem=/work check/app bash -c 'cd $SRC/build_flatpak/trolli_tests && ./trolli_gradient_tests $*'" 2>&1 | tail -40;;
slice) p=$1; shift; o=$B/slicetest/out-zshift/merged/$p; mkdir -p "$o"; slot; s=$SECONDS
  box 3 4g "flatpak build --bind-mount=$SRC=/work/wp/merged --bind-mount=/app/share/Snapmaker_Orca=/work/wp/merged/resources --filesystem=/work --env=LC_ALL=C.UTF-8 build-dir $SRC/build_flatpak/src/snapmaker-orca --datadir /tmp/d --slice 0 --outputdir /work/slicetest/out-zshift/merged/$p --debug 3 $* /work/slicetest/proj/$p.3mf" > "$o/log.txt" 2>&1
  echo "$p: exit $? in $((SECONDS-s)) s, $(ls "$o"/*.gcode 2>/dev/null | wc -l) files, log $o/log.txt";;
esac
