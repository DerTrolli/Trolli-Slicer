cd ~/lab/build/snapmaker-orca; G=check/gui-win; D=./flame/do.sh; mkdir -p flame/cam
i=0; for t in final pkg052 light final pkg052; do i=$((i+1))
 podman ps --format '{{.Names}}' | grep -q '^win-' && { touch $G/quit; for k in $(seq 20); do sleep 1; podman ps --format '{{.Names}}' | grep -q '^win-' || break; done; }
 rm -f $G/out/*.png $G/app.log; ./flame/win.sh $t mybenchies.3mf > /dev/null; for k in $(seq 40); do sleep 1; [ -s $G/app.log ] && break; done; sleep 35
 $D a 40 <<'X'
W=$(xt wins | sort -k4 -n | tail -1 | cut -d" " -f1); xt place $W 0 0 1600 1000; sleep 3; xt focus $W; xt click 130 49; sleep 5; xt move 640 300; sleep 3; shot cam
X
 cp $G/out/cam.png flame/cam/$i-$t.png; done; touch $G/quit; sleep 8; md5sum flame/cam/*.png; podman ps --format '{{.Names}}'
