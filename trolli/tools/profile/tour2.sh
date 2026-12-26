#!/bin/bash
# tour.sh <tag> <project>: the same walk through the window for each version, pictures in flame/tour2/<tag>/<project>
cd $HOME/lab/build/snapmaker-orca; t=$1; p=$2; G=check/gui-win; O=flame/tour2/$t/${p%.3mf}; mkdir -p $O
podman ps --format '{{.Names}}' | grep '^win-' && { touch $G/quit; sleep 12; }
./flame/win.sh $t $p > /dev/null; for i in $(seq 1 60); do sleep 1; [ -s $G/app.log ] && break; done; sleep ${3:-45}
mem(){ q=$(pgrep -x $t | tail -1); echo "$1 $(grep VmRSS /proc/$q/status | tr -dc 0-9) $(grep VmHWM /proc/$q/status | tr -dc 0-9)" >> $O/mem.txt; }
go(){ cat > $G/$1.tmp; mv $G/$1.tmp $G/cmd/$1.sh; for i in $(seq 1 ${2:-60}); do sleep 1; [ -e $G/out/$1.done ] && break; done; }
rm -f $O/mem.txt; pgrep -x $t > /dev/null || { echo "$t does not run"; tail -5 $G/app.log; exit 1; }
go a <<'X'
W=$(xt wins | sort -k4 -n | tail -1 | cut -d" " -f1); xt place $W 0 0 1600 1000; sleep 2; xt focus $W; xt move 640 300; sleep 3; shot a
X
mem start
go b 150 <<X
xt click 1290 49; sleep ${4:-50}; xt move 640 300; sleep 3; shot b
X
mem sliced
# view types: open the list, walk with the mouse
n=0; for y in 124 168 190 212 234 256 278 300 322 146; do n=$((n+1)); go v$n <<X
xt move 640 300; sleep 1; xt slow 1397 95 2; xt move 1390 98; sleep 4; [ $n = 1 ] && shot list; xt slow 1340 $y 2; xt move 640 300; sleep 5; shot v$n
X
done
go w 60 <<'X'
xt sdrag 1579 211 1579 500; xt move 640 300; sleep 4; shot w1; xt sdrag 1313 980 1000 980; xt move 640 300; sleep 4; shot w2; xt sdrag 700 500 900 600; xt move 640 300; sleep 4; shot w3; xt wheel 800 600 5; xt move 640 300; sleep 4; shot w4
X
go x 60 <<'X'
xt click 130 49; sleep 4; xt move 640 300; sleep 1; shot x1; xt click 293 49; sleep 4; xt move 640 300; sleep 2; shot x2; xt click 455 49; sleep 6; shot x3
X
mem end; mv $G/out/*.png $O/; cp $G/app.log $O/; touch $G/quit; cat $O/mem.txt; ls $O | wc -l
