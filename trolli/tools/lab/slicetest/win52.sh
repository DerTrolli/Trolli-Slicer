cd ~/lab/build/snapmaker-orca
cp build-dir/files/bin/snapmaker-orca flame/bin/pkg052
bash flame/tour3.sh pkg052 2>&1 | tail -30
ls flame/tour3; for u in up1 up2; do for t in final pkg052; do [ -f flame/tour3/$t/$u.gcode ] && echo "$t $u $(grep -v '^;' flame/tour3/$t/$u.gcode | sed 's/;.*//' | md5sum | cut -c1-12) $(grep -c . flame/tour3/$t/$u.gcode)"; done; done
echo "slice without window: $(cat flame/step/pkg052/mybenchies/plate_1.gcode.cmd | md5sum | cut -c1-12)"; diff <(grep -v '^;' flame/tour3/final/up1.gcode | sed 's/;.*//') <(grep -v '^;' flame/tour3/pkg052/up1.gcode | sed 's/;.*//') | head -8
podman ps --format '{{.Names}}'; echo TOURDONE
T="q-s1 q-s10 q-s100 q-d10 t-size-0.5 t-size-1 t-size-2 t-size-4 t-sizes-mix t-mech-plate t-mech-gear t-mech-helical t-mech-lattice t-mech-gears9 t-mech-tower t-mech-ksr t-sup-bunny-grid t-sup-bunny-organic t-sup-bunny-strong t-detail-ball t-wall-classic t-wall-arachne t-fill-grid t-fill-gyroid t-fill-cubic t-layer-0.12 t-layer-adaptive t-multi-cube t-multi-stripes t-vyper-benchy t-vyper-plate"
VERS="original=slicetest/stock,0.5.2 package=build-dir" python3 bench/bench.py bench "$T" 2; echo ORIGDONE
