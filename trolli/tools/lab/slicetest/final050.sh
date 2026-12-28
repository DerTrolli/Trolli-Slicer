#!/usr/bin/env bash
# final050.sh: everything for the merged 0.5.0 after the last build of wp/merged; result in slicetest/final/*.txt
cd ~/lab/build/snapmaker-orca/slicetest; mkdir -p final
until grep -q "^exit" ../wp/merged.run; do sleep 5; done; grep -q "^exit 0" ../wp/merged.run || { cat ../wp/merged.run; exit 1; }
nc(){ grep -vE "^;" "$1"; }
cmpg(){ [ -f "$1" ] && [ -f "$2" ] || { echo "$3: MISSING FILE"; return; }; if cmp -s <(nc "$1") <(nc "$2"); then echo "$3: identical"; else echo "$3: DIFFERENT, $(diff <(nc "$1") <(nc "$2") | grep -c '^[<>]') lines"; fi; }
OFF="x-plain f-supp base x-lying x-flat k-base k-x-lying k-own k-3lay k-1wall h-1wall h-arachne h-solid k-benchyp k-benchy f-one mybenchies"
ON="tops-base-a7 speed-base speed-mybenchies walls-all-mybenchies walls-all-k-own body-base8 bridge-chkx bridge-win-a bridge-mybenchies-c tower-b1mixz tower-bcross profiles-k1cmix all-base all-mybenchies all-win all-kbenchyp"
VY="vy-cyl vy-benchy vy-tree vy-raft vy-scarf vy-classic"
Z=$(ls proj | grep -E "^zshift-r2-" | grep -v samep | sed 's/.3mf//'); Z="$Z zshift-four zshift-benchy"
[ -d out-merged-before ] || mv out-merged out-merged-before
../wp.sh test merged > final/tests.txt 2>&1 &
echo $OFF $VY $ON $Z zshift-r2-samep | xargs -n1 -P2 ../wp.sh slice merged > final/slices.txt 2>&1; wait
{ echo "== switches off against 0.4.0"; for p in $OFF; do cmpg ref40/$p.gcode out-merged/$p/plate_1.gcode $p; done
  echo "== Vyper against 0.4.0"; for p in $VY; do cmpg out/$p/plate_1.gcode out-merged/$p/plate_1.gcode $p; done
  echo "== before and after the merge of the slopes"; for p in $OFF $ON; do cmpg out-merged-before/$p/plate_1.gcode out-merged/$p/plate_1.gcode $p; done
  echo "== slopes against their own package"; for p in $Z; do cmpg out-zshift/$p/plate_1.gcode out-merged/$p/plate_1.gcode $p; done
  echo "== refused as planned?"; tail -3 out-merged/zshift-r2-samep/log.txt | cut -c1-250; ls out-merged/zshift-r2-samep; } > final/compare.txt 2>&1
R="mybenchies all-mybenchies all-win h-arachne h-solid k-benchyp tower-bcross zshift-benchy vy-tree"; mkdir -p out-first; for p in $R; do mkdir -p out-first/$p; cp out-merged/$p/plate_1.gcode out-first/$p/; done
echo $R | xargs -n1 -P2 ../wp.sh slice merged > /dev/null 2>&1; { echo "== sliced twice"; for p in $R; do cmpg out-first/$p/plate_1.gcode out-merged/$p/plate_1.gcode $p; done; } > final/repeat.txt
T=../wp/merged/trolli/tools/slicecheck; O=$PWD
f(){ for p in "$@"; do echo out-merged/$p/plate_1.gcode; done; }
nice -n 10 podman run --rm --network=none --cpus=6 --memory=6g -v "$PWD":/w -w /w ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 bash check-all.sh $(f $OFF $ON) ref40/h-arachne.gcode ref40/h-1wall.gcode ref40/k-benchyp.gcode ref40/k-benchy.gcode ref40/mybenchies.gcode ref40/base.gcode > final/gcheck.txt 2>&1
cd ~; for p in mybenchies bridge-mybenchies-c all-mybenchies all-win bridge-win-a bridge-chkx k-benchyp all-kbenchyp; do echo $p; done | xargs -P5 -I{} sh -c "nice -n 10 python3 -I $O/$T/aircut.py $O/out-merged/{}/plate_1.gcode > $O/final/air-{}.txt 2>&1"
echo done
