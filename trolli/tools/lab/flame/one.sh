#!/bin/bash
cd $HOME/lab/build/snapmaker-orca; O=flame/step; t=final
echo "== fin-a-zbyobj3"; ./flame/md5.sh 050 fin-a-zbyobj3 6 3; ./flame/md5.sh final fin-a-zbyobj3 3 3; ./flame/step.sh slice fix1 fin-a-zbyobj3; ./flame/step.sh cmp fix1 final fin-a-zbyobj3
diff $O/050/fin-a-zbyobj3/plate_1.gcode.full $O/final/fin-a-zbyobj3/plate_1.gcode.full | head -12 | cut -c1-120; for d in 050 final; do awk '/^;TYPE:|^; FEATURE:/{k=$0} /^G1.* E/{c[k]++} END{for(x in c) printf "%s=%d ",x,c[x]; print ""}' $O/$d/fin-a-zbyobj3/plate_1.gcode.full; done
L="$(sed -n 's/^L="\(.*\)"/\1/p' flame/step.sh)"; A="$L $(cat flame/sup.list) $(tr '\n' ' ' < flame/ext.list)"
echo $A | tr ' ' '\n' | grep . | sort -u | xargs -n14 | while read -r b; do ./flame/step1.sh slice1 $t -c1 "$b" < /dev/null | grep -v "exit 0"; done > flame/last-final/one.txt
echo "== one core"; ./flame/step.sh cmp $t $t-c1 "$A" | grep -v "files 0 0"; echo ONEDONE
