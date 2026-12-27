#!/bin/bash
# after.sh: waits until go.sh is through with everything, then the look inside every slicer (peek.py)
cd ~/lab/build/snapmaker-orca/show
until grep -q '^settings2' stages.txt; do sleep 60; done
python3 peek.py . original,trolli,orca,bambu,prusa,cura 8,1 . 300 >> log-peek.txt 2>&1; echo "peek $(date +%T)" >> stages.txt
