cd ~/lab/build/snapmaker-orca/show
D=$(pgrep -u $USER -fx "bash go2.sh"); R=$(pgrep -u $USER -f "^python3 run.py . original=slicetest/stock")
[ -n "$D" ] && kill $D; [ -n "$R" ] && kill $R; sleep 1; for c in $(podman ps --format '{{.Names}}' | grep '^show-'); do podman kill $c; done
mv grid.db probe-last.db; rm -f grid.db-* stage.txt stages.txt; rm -rf gout
nohup setsid bash go.sh > go.log 2>&1 < /dev/null & sleep 12; pgrep -af "go.sh|run.py"; tail -2 log1.txt; df -h . | tail -1
