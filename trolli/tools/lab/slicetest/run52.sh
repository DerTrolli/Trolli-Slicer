cd ~/lab/build/snapmaker-orca
[ -d build-dir-051 ] || cp -a --reflink=auto build-dir build-dir-051
nice -n 10 env BASE=$PWD bash snapmaker-orca-linux/trolli/tools/build/server-build.sh build > build-run43-0.5.2.log 2>&1 < /dev/null; echo build exit $?
grep -nE " error: |FAILED|undefined reference|Killed" build-run43-0.5.2.log | cut -c1-300 | head -20
for f in Brim CutSurface DistanceField TreeNode GCode SeamPlacer Model TreeModelVolumes TriangleSetSampling; do echo "$f $(grep -c "/$f.cpp" build-run43-0.5.2.log)"; done | tr '\n' ' '; echo
ls -la --time-style=full-iso out/trolli-slicer.flatpak build-dir/files/bin/snapmaker-orca; sha256sum out/trolli-slicer.flatpak; tail -3 build-run43-0.5.2.log
strings build-dir/files/bin/snapmaker-orca | grep -m1 -x "0\.5\.2"
sed 's/\[ \$v = 050 \]/[ $v = pkg052 ]/' flame/step.sh > flame/step-pkg.sh; chmod +x flame/step-pkg.sh
L="$(ls flame/step/holes2 | tr '\n' ' ')"
./flame/step-pkg.sh slice pkg052 "$L" | grep -v "exit 0"; ./flame/step-pkg.sh cmp holes2 pkg052 "$L"; echo B52DONE
