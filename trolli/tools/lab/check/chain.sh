#!/bin/bash
# waits for run 21, then builds the final code as run 22
B=~/lab/build/snapmaker-orca; cd $B
while podman ps --format "{{.Names}}" | grep -qx orca-build; do sleep 5; done; sleep 3
echo "run 21: $(tail -1 build-run21-0.3.6-pre.log | cut -c1-150)"
BASE=$B bash snapmaker-orca-linux/trolli/tools/build/server-build.sh build > build-run22-0.3.6.log 2>&1; echo "run 22 exit $?"
grep -m5 " error: " build-run22-0.3.6.log; grep -c "GCode.cpp.o" build-run22-0.3.6.log; ls -la out | tail -3; sha256sum out/trolli-slicer.flatpak
