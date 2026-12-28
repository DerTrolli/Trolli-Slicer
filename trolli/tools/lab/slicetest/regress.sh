#!/usr/bin/env bash
# regress.sh <package> [projects...]: slice with the package and compare every move with 0.4.0 (ref40)
cd ~/lab/build/snapmaker-orca/slicetest; n=$1; shift; P=${*:-x-plain f-supp e-support base x-lying k-base}
echo $P | xargs -n1 -P3 ../wp.sh slice $n
for p in $P; do
  a=ref40/$p.gcode; b=out-$n/$p/plate_1.gcode; [ -f $b ] || { echo "$p: NO GCODE"; tail -3 out-$n/$p/log.txt; continue; }
  if cmp -s <(grep -vE "^;" $a) <(grep -vE "^;" $b); then echo "$p: same moves as 0.4.0"; else echo "$p: DIFFERENT, $(diff <(grep -vE "^;" $a) <(grep -vE "^;" $b) | grep -c "^[<>]") lines"; for f in $a $b; do grep -E "estimated printing time|total filament used \[g\]|total filament change" $f | tr "\n" " "; echo; done; fi
done
