#!/bin/bash
# waits for the running build, then says how it went
cd ~/lab/build/snapmaker-orca
until [ -z "$(podman ps -q --filter name=orca-build)" ]; do sleep 10; done; sleep 5
grep -nE "error:|Error [0-9]|FAILED|undefined reference" $1 | head -20; tail -3 $1 | cut -c1-300; ls -la --time-style=full-iso out/trolli-slicer.flatpak
