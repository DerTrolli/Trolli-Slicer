#!/bin/bash
# chain.sh <old> <step>...: builds the steps in flame/steps one after another; each is compared with the one before (G-code, then time)
cd ~/lab/build/snapmaker-orca; old=$1; shift
G=$(ls slicetest/proj | sed -n "s/^\(g-[0-3]-1.*\)\.3mf$/\1/p" | tr "\n" " "); L="$(cat flame/ext.list | tr "\n" " ") $(cat flame/sup.list | tr "\n" " ") $G"
T="g-0-1-standard g-2-1-standard g-3-1-standard k-benchyp mybenchies vy-tree sty-vy-organic paint-halves"
sum(){ python3 - "$1" <<'P'
import sys,re,collections,statistics as st
d=collections.defaultdict(lambda:collections.defaultdict(list)); o=[]
for l in open(sys.argv[1]):
    m=re.match(r'RES exit 0 file (\d+) rss (\d+) (\S+) (\S+)',l)
    if m: d[m[4]][m[3]].append((int(m[1]),int(m[2]))); o.append(m[3]) if m[3] not in o else None
for p,v in d.items():
    a,b=(v[x] for x in o); f=lambda q,i:st.median(x[i] for x in q)
    print(f"{p:18} {f(a,0)/1000:7.2f} -> {f(b,0)/1000:7.2f} s ({100*f(b,0)/f(a,0)-100:+.1f} %)   {f(a,1):.0f} -> {f(b,1):.0f} MB")
P
}
if [ "$1" = -t ]; then echo "=== time base053 -> $old"; flame/step.sh time base053 $old "$T" 3 > flame/t-$old.log 2>&1; sum flame/t-$old.log; shift; fi
for n in "$@"; do echo "=== $n (compared with $old)"
  (cd flame/steps/$n && find . -type f -print0 | while IFS= read -r -d '' f; do cmp -s "$f" ../../../wp/flame/"$f" || cp "$f" ../../../wp/flame/"$f"; done)
  ./wp.sh build flame > flame/b.log 2>&1 || { cat flame/b.log; exit 1; }
  tail -1 flame/b.log; flame/step.sh keep $n > /dev/null
  (flame/step.sh slice $n; flame/step.sh slice $n "$L") > flame/slice-$n.log 2>&1
  flame/step.sh cmp $old $n; flame/step.sh cmp $old $n "$L"
  flame/step.sh time $old $n "$T" 3 > flame/t-$n.log 2>&1; sum flame/t-$n.log
  old=$n
done
