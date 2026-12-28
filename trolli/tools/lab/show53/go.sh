#!/bin/bash
# go.sh <program in flame/bin>: the 36 projects of the comparison with the new version; 0.5.2 with 1 and 8 cores shows whether the server is as fast as last time
cd ~/lab/build/snapmaker-orca/show53; ln -f ../flame/bin/$1 program || cp ../flame/bin/$1 program
python3 grid_run.py . trolli053,trolli 8,1 1 . ; python3 grid_run.py . trolli053 4,2 1 . ; python3 grid_run.py . trolli053,trolli 8,1 2 .
