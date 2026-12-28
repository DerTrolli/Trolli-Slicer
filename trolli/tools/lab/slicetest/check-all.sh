cd /w; i=0; for f in "$@"; do i=$((i+1)); ./gcheck $f > /tmp/$i.t & done; wait; for k in $(seq $i); do cat /tmp/$k.t; done
