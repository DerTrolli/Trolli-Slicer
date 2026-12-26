cd ~/lab/build/snapmaker-orca; sed '/^case \$1 in/,$d' flame/proof.sh > flame/lib.sh; . flame/lib.sh
for p in $1; do for r in $2; do for v in A B; do echo "$v $p $r"; done; done; done | xargs -P4 -L1 bash -c 'one $0 $1 $2 0-15 >/dev/null'
for p in $1; do for v in A B; do for r in $2; do echo "$p $v $r $(grep -vE "^;" $O/$v-$p-$r/plate_1.gcode | sed "s/;.*//" | md5sum | cut -c1-8) $(grep -vE "^(;|M73)" $O/$v-$p-$r/plate_1.gcode | sed "s/;.*//" | md5sum | cut -c1-8)"; done; done; done
