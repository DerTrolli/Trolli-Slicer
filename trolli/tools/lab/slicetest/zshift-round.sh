#!/bin/bash
# zshift-round.sh projects...: slice and check
cd ~/lab/build/snapmaker-orca/slicetest
echo $* | xargs -n1 -P3 ./zshift-wp.sh slice zshift | grep -v "exit 0"
for p in $*; do [[ $p == *shapes* || $p == zshift-iio || $p == zshift-inffirst || $p == zshift-varlay || $p == zshift-all ]] && python3 -I zshift-check.py check out-zshift/$p/plate_1.gcode; done
bash zshift-zmap.sh $(for p in $*; do echo out-zshift/$p/plate_1.gcode; done) | grep -vE "goes on|long travel|travel after Sparse|Prime tower: |per second|^ +mm|0.0     0.0     0.0, [0-9.]+ .[0-9]+. \| +[0-9.]+ +0.0 "
