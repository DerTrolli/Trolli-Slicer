#!/bin/bash
# do.sh <name> [seconds]: runs the commands from standard input in the test window
G=$HOME/lab/build/snapmaker-orca/check/gui-win; rm -f $G/out/$1.done; cat > $G/$1.tmp; mv $G/$1.tmp $G/cmd/$1.sh; for i in $(seq 1 $((${2:-60}*2))); do sleep .5; [ -e $G/out/$1.done ] && break; done; cat $G/out/$1.txt
