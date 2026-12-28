cd ~/lab/build/snapmaker-orca/show
R=$(pgrep -u $USER -f "^python3 run.py . original=slicetest/stock"); kill -STOP $R; trap "kill -CONT $R" EXIT
while podman ps --format '{{.Names}}' | grep -q '^show-'; do sleep 1; done
mv grid.db old-probe-$(date +%s).db 2>/dev/null; rm -f grid.db-*; KEEP=1 timeout 200 python3 grid_run.py . ${2:-original,trolli,orca,bambu,prusa,cura} 8 1 "${1:-^g-1-5-(standard|supports|strong)$}" 60
python3 - <<E
import sqlite3
for r in sqlite3.connect("grid.db").execute("select kind,slicer,exit,seconds,ram_mb,layers,filament_g,extruded,message from runs where id>(select coalesce(max(id),0)-1 from runs)-18 order by id"): print(*r)
E
