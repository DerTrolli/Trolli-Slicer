#!/bin/bash
# memspread.sh <project> <runs> <program>...: spread of the peak memory, one core each, 6 runs side by side (no times)
cd ~/lab/build/snapmaker-orca; p=$1; n=$2; shift 2
one(){ i=$1; v=$2; p=$3; c=$((i%8)); flame/run4.sh $v ms-$v-$i $p 0 0 $c >/dev/null; echo "$v $(grep -o "Peak memory usage: [0-9]*MB" flame/out/ms-$v-$i/log.txt | tail -1 | grep -o "[0-9]*MB" | tr -d MB)"; }
export -f one; i=0; for r in $(seq $n); do for v in "$@"; do echo "$i $v $p"; i=$((i+1)); done; done | xargs -P 6 -L1 bash -c "one \$0 \$1 \$2" | sort | awk "{a[\$1]=a[\$1]\" \"\$2} END{for(k in a){split(a[k],q,\" \");m=9999999;for(j in q)if(q[j]<m)m=q[j];print k\":\",a[k],\" smallest\",m}}" | sort
