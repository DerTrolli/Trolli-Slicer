#!/bin/bash
# many.sh <tag> <project> <times> [cores] [at once]: slices again and again; which layers and features are not always the same?
cd $HOME/lab/build/snapmaker-orca; v=$1; p=$2; n=$3; c=${4:-0-15}
sed "s#one \$0 \$1 \"\" 0-15#one \$0 \$1 -m\$2 $c#;s#-P3 -L1#-P${5:-3} -L1#;s#for p in \${2:-\$L}; do echo \"\$v \$p\"; done#for k in \$(seq 1 $n); do echo \"\$v $p \$k\"; done#" flame/step.sh > flame/many-$v-$p.sh; chmod +x flame/many-$v-$p.sh
./flame/many-$v-$p.sh slice $v $p | grep -v "exit 0"; python3 -I flame/many.py $v $p $n
