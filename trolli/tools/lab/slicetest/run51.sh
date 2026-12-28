cd ~/lab/build/snapmaker-orca
podman ps --format '{{.Names}}' | grep '^win-' && { touch check/gui-win/quit; sleep 15; }
[ -d build-dir-050 ] || cp -a --reflink=auto build-dir build-dir-050
nice -n 10 env BASE=$PWD bash snapmaker-orca-linux/trolli/tools/build/server-build.sh build > build-run42-0.5.1.log 2>&1 < /dev/null; echo build exit $?
grep -nE " error: |FAILED|undefined reference|test cases|Killed" build-run42-0.5.1.log | cut -c1-300 | head -30
ls -la out/trolli-slicer.flatpak; sha256sum out/trolli-slicer.flatpak; ls -la build-dir/files/bin/snapmaker-orca; tail -5 build-run42-0.5.1.log
sed 's/\[ \$v = 050 \]/[ $v = pkg051 ]/' flame/step.sh > flame/step-pkg.sh; chmod +x flame/step-pkg.sh; grep -c "pkg051" flame/step-pkg.sh
L="$(sed -n 's/^L="\(.*\)"/\1/p' flame/step.sh) $(cat flame/sup.list) $(tr '\n' ' ' < flame/ext.list)"
./flame/step-pkg.sh slice pkg051 "$L" | grep -v "exit 0"; ./flame/step-pkg.sh cmp final pkg051 "$L" | grep -v "files 0 0"
for p in mybenchies x-plain base; do for t in 050 pkg051; do echo "$t $p $(head -c 3000 flame/step/$t/$p/plate_1.gcode.full | grep -a "generated")"; done; done; echo B51DONE
