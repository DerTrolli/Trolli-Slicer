sed -i '/^for t in lp st; do echo "== /d' /work/check/check3b.sh; . /work/check/check3b.sh
c++filt < /tmp/o/lp.und | sed 's/(.*//;s/<.*//' | awk -F:: '{print $1"::"$2}' | sort | uniq -c | sort -rn | head -40
ls /app/lib64/*.a /app/lib/*.a 2>/dev/null | xargs -n1 basename | tr '\n' ' '; find $O -name "*.a" | sed "s|$O||" | tr '\n' ' '
