#!/bin/bash
# tour3.sh <tag>: four Benchies in the window: slice, upload, cut, slice, undo, slice, upload, quit; pictures and files in flame/tour3/<tag>
cd $HOME/lab/build/snapmaker-orca; t=$1; G=check/gui-win; O=flame/tour3/$t; mkdir -p $O; D=./flame/do.sh
podman ps --format '{{.Names}}' | grep '^win-' && { touch $G/quit; sleep 15; }
rm -f $G/out/*.png $G/mock/uploads/*; W=./flame/win.sh; [ "$2" = trim ] && W=./flame/win-trim.sh; rm -f $G/trim.txt
$W $t mybenchies.3mf > /dev/null; for i in $(seq 1 60); do sleep 1; [ -s $G/app.log ] && break; done; sleep 60
m(){ q=$(pgrep -x $t | tail -1); echo "$1 $(grep VmRSS /proc/$q/status | tr -dc 0-9)"; }
m start
$D a 40 <<'E'
W=$(xt wins | sort -k4 -n | tail -1 | cut -d" " -f1); xt place $W 0 0 1600 1000; sleep 2; xt focus $W; xt click 1290 49; xt move 640 300
E
sleep 45; m sliced
if [ "$2" = trim ]; then kill -USR2 $(pgrep -x $t | tail -1); sleep 5; m trimmed; cat $G/trim.txt; touch $G/quit; exit; fi
$D b 90 <<'E'
xt click 1475 49; sleep 9; shot b1; xt click 934 532; sleep 35; xt click 130 49; sleep 5; xt move 640 300; sleep 2; shot b2
E
mv $G/mock/uploads/*.gcode $O/up1.gcode
$D c 90 <<'E'
xt move 980 535; sleep 2; xt slow 985 535 2; sleep 3; xt slow 1087 95 2; sleep 6; shot c1; xt slow 1166 442 2; sleep 12; xt move 640 300; sleep 3; shot c2; xt slow 1290 49 1; sleep 50; xt move 640 300; sleep 3; shot c3
E
m cut
$D d 120 <<'E'
xt click 130 49; sleep 5; xt slow 174 14 1; sleep 8; xt move 640 300; sleep 3; shot d1; xt slow 210 14 1; sleep 8; xt move 640 300; sleep 3; shot d2; xt slow 174 14 1; sleep 8; xt move 640 300; sleep 3; shot d3; xt slow 1290 49 1; sleep 50; xt move 640 300; sleep 3; shot d4
E
m undo
$D e 90 <<'E'
xt click 1475 49; sleep 9; shot e1; xt click 934 532; sleep 35; shot e2; xt wins
E
mv $G/mock/uploads/*.gcode $O/up2.gcode; mv $G/out/*.png $O/; cp $G/app.log $O/; pgrep -x $t > /dev/null && echo "still runs" || echo "GONE"
touch $G/quit; sleep 15; ls -la $O
