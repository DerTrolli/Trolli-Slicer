cd ~/lab/build/snapmaker-orca/show; V=original=slicetest/stock,0.5.2=build-dir
C="^(a-copies-(1|5|25)|a-tri-same-2|a-tri-detail-1000000|a-size-3|a-holes-16|a-layer-0.08|a-scaled-5|a-colors-3|t-sup-bunny-(grid|organic)|t-fill-(gyroid|cubic)|t-mech-(helical|lattice|gears9)|t-wall-arachne|t-multi-stripes)$"
python3 run.py . $V 2 0-7 "^(a-|o-|c-)" 300 > log1.txt 2>&1; echo 1 > stage.txt
for c in "1 0" "2 0-1" "4 0-3" "16 0-15"; do set -- $c; python3 run.py . $V 2 $2 "$C" 600 cores$1 > log-cores$1.txt 2>&1; done; echo 2 > stage.txt
python3 run.py . $V 2 0-7 "^t-" 300 > log2.txt 2>&1; echo 3 > stage.txt
python3 run.py . $V 1 0-7 "^s-" 300 > log3.txt 2>&1; echo 4 > stage.txt
for i in 0 1 2; do python3 run.py . 0.5.0=build-dir-050 1 $((i*5))-$((i*5+4)) "^(a|o|c|t|s)-.*$" 300 same $i/3 > log4-$i.txt 2>&1 & done; wait; echo 5 > stage.txt
python3 run.py . $V 2 0-7 "^s-" 300 > log5.txt 2>&1; echo 6 > stage.txt
