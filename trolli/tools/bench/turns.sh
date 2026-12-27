cd ~/lab/build/snapmaker-orca; cp results.db /dev/null 2>/dev/null; cp bench/results.db bench/results-series-052.db
echo "== timing in turns"; VERS=0.5.1=build-dir,0.5.2=build-dir-new python3 bench/bench.py bench "t-fill-grid t-fill-lockedzag t-fill-cubic t-fill-hilbertcurve t-layer-adaptive t-mech-modifier t-fill-lateral-lattice t-all-figure" 3
mkdir -p bench/d52; IMG=ghcr.io/flathub-infra/flatpak-github-actions:gnome-49
echo "== kinds"; for t in $(cat bench/differ.txt); do for v in 051 052; do d=build-dir; [ $v = 052 ] && d=build-dir-new; o=bench/d52/$v/$t; mkdir -p $o
 podman run --rm --privileged --network=none --memory=20g -v $PWD:/work $IMG flatpak build --filesystem=/work --env=LC_ALL=C.UTF-8 /work/$d taskset -c 0-15 /app/bin/snapmaker-orca --datadir /tmp/d --slice 0 --outputdir /work/$o /work/bench/proj/$t.3mf > $o/log.txt 2>&1; done
 A=bench/d52/051/$t/plate_1.gcode; B=bench/d52/052/$t/plate_1.gcode; echo "# $t moves $(grep -c '^G' $A) changed $(diff <(grep '^G' $A) <(grep '^G' $B) | grep -c '^>') config $(diff <(grep '^; .* = ' $A) <(grep '^; .* = ' $B) | grep -c '^>')"; python3 bench/kind.py $A $B | grep -v "all the same"; done; echo CMPDONE
