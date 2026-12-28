#!/bin/bash
# memwhich.sh <project> <cores> <program>...: peak memory of several programs of flame/bin with one project of the comparison, two rounds
cd ~/lab/build/snapmaker-orca; ln -f show/grid/$1.3mf slicetest/proj/$1.3mf 2>/dev/null; p=$1; c=$2; shift 2
for r in 1 2; do for v in "$@"; do flame/run4.sh $v mw-$v $p 0 0 $c | sed -E 's/ user.*//' | tr '\n' ' '; grep -o "Peak memory usage: [0-9]*MB" flame/out/mw-$v/log.txt | sort -t: -k2 -n | tail -1; done; done
