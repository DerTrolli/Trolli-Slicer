#!/bin/bash
# syntax check of one big GUI file with the flags of the build (optimising needs more than 4 GB)
B=$HOME/lab/build/snapmaker-orca; SRC=/run/build/Snapmaker_Orca; n=zshift; f=$1
nice -n 10 podman run --rm --name wp-$n-syntax-$$ --privileged --network=none --cpus=2 --memory=4g --memory-swap=4g -v $B:/work -w /work ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 bash -c "flatpak build --bind-mount=$SRC=/work/wp/$n --filesystem=/work check/app bash -c 'cd $SRC/build_flatpak/src/slic3r && D=CMakeFiles/libslic3r_gui.dir/flags.make; eval g++ \$(grep -hE \"^CXX_(DEFINES|INCLUDES|FLAGS)\" \$D | sed \"s/^[A-Z_]* = //\" | tr \"\\n\" \" \") -O0 -w -fsyntax-only $SRC/src/slic3r/$f'" > /tmp/zsyn.log 2>&1; echo exit $?; grep -E "error|Killed" /tmp/zsyn.log | head
echo done
