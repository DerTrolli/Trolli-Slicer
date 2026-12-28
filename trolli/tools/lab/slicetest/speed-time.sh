#!/usr/bin/env bash
# speed-time.sh <project> <runs> <package>...: slicing time, packages in turn, with nothing else of wp.sh running (takes its locks)
B=$HOME/lab/build/snapmaker-orca; IMG=ghcr.io/flathub-infra/flatpak-github-actions:gnome-49; SRC=/run/build/Snapmaker_Orca; p=$1; runs=$2; shift 2
[ -n "${ALONE:-}" ] && { exec 9>"$B/wp/.lock"; flock 9; }; exec 7>"$B/wp/.slot1" 8>"$B/wp/.slot2"; flock 7; flock 8
for r in $(seq $runs); do for n in "$@"; do
  o=$B/slicetest/out-speed/time-$n-$p; mkdir -p "$o"
  podman run --rm --name "wp-speed-time-$$" --privileged --network=none --cpus=3 --memory=4g --memory-swap=4g -v "$B":/work -w /work "$IMG" bash -c "time flatpak build --bind-mount=$SRC=/work/wp/$n --bind-mount=/app/share/Snapmaker_Orca=/work/wp/$n/resources --filesystem=/work --env=LC_ALL=C.UTF-8 ${ENVS:-} build-dir $SRC/build_flatpak/src/snapmaker-orca --datadir /tmp/d --slice 0 --outputdir /work/slicetest/out-speed/time-$n-$p --debug 3 ${EXTRA:-} /work/slicetest/proj/$p.3mf >/work/slicetest/out-speed/time-$n-$p/log$r.txt 2>&1; grep usage_usec /sys/fs/cgroup/cpu.stat" 2>&1 | tr '\n' ' ' | sed "s/^/$n run $r: /"; cp "$o/plate_1.gcode" "$o/r$r.gcode"; echo " $(grep -vE "^;" "$o/r$r.gcode" | md5sum | cut -c1-8) load $(cut -d' ' -f1 /proc/loadavg)"
done; done
