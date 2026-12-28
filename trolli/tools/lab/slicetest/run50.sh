cd ~/lab/build/snapmaker-orca
nice -n 10 env BASE=$PWD bash snapmaker-orca-linux/trolli/tools/build/server-build.sh build > build-run41-0.5.0.log 2>&1 < /dev/null; echo build exit $?
grep -nE " error: |FAILED|undefined reference|test cases|Killed" build-run41-0.5.0.log | cut -c1-300 | head -30
ls -la out/trolli-slicer.flatpak; sha256sum out/trolli-slicer.flatpak
