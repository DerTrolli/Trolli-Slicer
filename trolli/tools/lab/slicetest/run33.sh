cd ~/lab/build/snapmaker-orca
mkdir -p slicetest/keep-r32; for n in base x-lying x-flat x-plain; do cp slicetest/out/$n/plate_1.gcode slicetest/keep-r32/$n.gcode; done
nice -n 10 env BASE=$PWD bash snapmaker-orca-linux/trolli/tools/build/server-build.sh build > build-run33-0.3.9.log 2>&1 < /dev/null; echo build exit $?
grep -nE " error: |FAILED|undefined reference|test cases" build-run33-0.3.9.log | cut -c1-300 | head
(for n in base x-lying x-flat; do bash slicetest/slice3.sh $n & done; bash slicetest/slice3.sh x-plain & wait)
cd slicetest
for n in base x-lying x-flat; do python3 -I thin.py keep-r32/$n.gcode; python3 -I thin.py out/$n/plate_1.gcode; done
python3 -I seq.py out/base/plate_1.gcode 40
cmp <(grep -v "^;" keep-r32/x-plain.gcode) <(grep -v "^;" out/x-plain/plate_1.gcode) && echo x-plain same
grep -hiE "mismatch|exhausted|deadlock|falling back" out/{base,x-lying,x-flat}/log.txt | cut -c1-200 | sort | uniq -c | head
python3 -I - out/base/plate_1.gcode <<'PY'
import re,sys,collections
ob=None;typ='';c=collections.Counter();bad=0
for l in open(sys.argv[1]):
    if l.startswith('EXCLUDE_OBJECT_START'): bad+=ob is not None; ob=l
    elif l.startswith('EXCLUDE_OBJECT_END'): bad+= ob is None or ob.split('=')[1]!=l.split('=')[1]; ob=None
    elif re.match(r'T\d\b',l) and ob: bad+=1
    elif l.startswith(';TYPE:'): typ=l[6:].strip()
    elif l.startswith('G1 ') and re.search(r' [XY].* E\d*\.?\d',l): c[(typ,ob is not None)]+=1
print('label faults',bad); [print(k,c[k]) for k in sorted(c)]
PY
cd ..; podman run --rm --network=none --cpus=4 --memory=4g -v "$PWD/slicetest":/w -w /w ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 bash check-all.sh out/{base,x-lying,x-flat,x-plain}/plate_1.gcode
