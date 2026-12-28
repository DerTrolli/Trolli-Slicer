#!/bin/bash
# zshift-r2.sh projects...: slice and check
cd ~/lab/build/snapmaker-orca/slicetest
echo $* | xargs -n1 -P3 ../wp.sh slice zshift | grep -v "exit 0"
for p in $*; do [[ $p == *shapes* || $p == zshift-iio || $p == zshift-inffirst || $p == zshift-varlay || $p == zshift-all || $p == zshift-r2-fuzz* ]] && { python3 -I zshift-r2-check.py check out-zshift/$p/plate_1.gcode 0.05 $([[ $p == *lower || $p == zshift-iio || $p == zshift-shapes* || $p == zshift-all || $p == zshift-varlay || $p == zshift-inffirst ]] && echo 35); python3 -I zshift-r2-jump.py out-zshift/$p/plate_1.gcode; }; done
bash zshift-zmap.sh $(for p in $*; do echo out-zshift/$p/plate_1.gcode; done) | grep -vE "goes on|long travel|travel after Sparse|Prime tower: |per second|^ +mm|0.0     0.0     0.0, [0-9.]+ .[0-9]+. \| +[0-9.]+ +0.0 "
