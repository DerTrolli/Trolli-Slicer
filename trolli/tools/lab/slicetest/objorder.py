import re,sys,collections
F=sys.argv[1];seq=[];c=collections.Counter();cent={}
rx=re.compile(r'EXCLUDE_OBJECT_DEFINE NAME=(\S+) CENTER=([\d.]+),([\d.]+)')
last=None
for l in open(F):
    if l.startswith('EXCLUDE_OBJECT_DEFINE'):
        m=rx.search(l)
        if m: cent[m[1]]=(float(m[2]),float(m[3]))
    elif l.startswith('EXCLUDE_OBJECT_START'):
        n=l.split('NAME=')[1].strip()
        if n!=last: seq.append(n);last=n
    elif re.match(r'T\d',l):
        if seq: c[tuple(seq)]+=1
        seq=[];last=None
print(cent)
names={n:i for i,n in enumerate(cent)}
for k,v in c.most_common(12): print(v,[names.get(n,n) for n in k])
