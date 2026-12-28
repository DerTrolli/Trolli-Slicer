cd ~/lab/build/snapmaker-orca/slicetest
python3 -I mk38.py && python3 -I mk39.py || exit 1
echo base x-lying x-flat x-plain k-base k-x-lying k-x-flat k-x-plain k-3lay k-1wall k-own k-benchy k-benchyp f-one h-off h-1wall h-3wall h-arachne h-solid mybenchies | xargs -n1 -P3 bash slice3.sh
for n in base x-lying x-flat x-plain; do cmp <(grep -vE "^;|EXCLUDE" keep-r35/$n.gcode) <(grep -vE "^;|EXCLUDE" out/$n/plate_1.gcode) >/dev/null && echo $n same moves as 0.3.9 || echo "$n differs (tower detour expected)"; done
for n in base k-base x-lying k-x-lying x-flat k-x-flat x-plain k-x-plain f-one k-benchy k-benchyp; do echo "$n $(python3 -I thin.py out/$n/plate_1.gcode | cut -c1-90)"; grep -E "estimated printing time|total filament used \[g\]" out/$n/plate_1.gcode | tr '\n' ' '; echo; done
python3 -I extraway.py keep-r35/base.gcode out/base/plate_1.gcode keep-r35/x-lying.gcode out/x-lying/plate_1.gcode
grep -ciE 'mismatch|exhausted|deadlock|falling back|z restore|clip leak' out/{base,x-lying,x-flat,k-base,k-x-lying,k-x-flat,k-benchy}/log.txt
cd ..; podman run --rm --network=none --cpus=6 --memory=4g -v "$PWD/slicetest":/w -w /w ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 bash check-all.sh out/{base,x-lying,k-base,k-x-lying,k-x-flat,k-x-plain,k-benchy,k-benchyp,h-1wall,h-3wall,h-arachne,h-solid,mybenchies}/plate_1.gcode
cd slicetest
echo "== joints"; for n in x-lying x-flat base mybenchies; do echo $n; timeout 100 python3 -I verify_join.py out/$n/plate_1.gcode | tail -4; done
echo "== object order"; for n in base mybenchies; do timeout 100 python3 -I objorder.py out/$n/plate_1.gcode | tail -6; done
echo "== per line type"; timeout 200 python3 -I cmpb.py keep-r35/base.gcode out/base/plate_1.gcode keep-r35/x-lying.gcode out/x-lying/plate_1.gcode 3DBenchy_PLA_12h51m.gcode out/mybenchies/plate_1.gcode | grep -v "^  {.total"
grep -ciE "mismatch|exhausted|deadlock|falling back" out/mybenchies/log.txt
