#!/bin/bash
# md5.sh <tag> <project> <times> [at once] [cores]: slices again and again and compares the checksums of the entire files (nothing is deleted)
cd $HOME/lab/build/snapmaker-orca; v=$1; p=$2; n=$3
sed "s#one \$0 \$1 \"\" 0-15#one \$0 \$1 -h\$2 ${5:-0-15}#;s#-P3 -L1#-P${4:-3} -L1#;s#for p in \${2:-\$L}; do echo \"\$v \$p\"; done#for k in \$(seq 1 $n); do echo \"\$v $p \$k\"; done#" flame/step.sh > flame/many-$v-$p.sh; chmod +x flame/many-$v-$p.sh
./flame/many-$v-$p.sh slice $v $p | grep -v "exit 0"; echo "$v $p: $(md5sum flame/step/$v/$p-h*/plate_1.gcode.full | cut -c1-8 | sort | uniq -c | sort -rn | awk "{printf \"%s x %s  \",\$1,\$2}")"
