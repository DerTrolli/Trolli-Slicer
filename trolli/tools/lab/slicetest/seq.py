import re,sys,collections
f=sys.argv[1];lay=0;tool=None;seq=[];cur=[];z=0;h=0;typ=''
for l in open(f):
    if l.startswith(';LAYER_CHANGE'): lay+=1; seq.append([]); 
    if l.startswith(';HEIGHT:'): h=float(l[8:])
    if l.startswith(';TYPE:'): typ=l[6:].strip()
    m=re.match(r'T(\d)\b',l)
    if m: tool=m[1]
    m=re.search(r' Z([\d.]+)',l) if l.startswith('G1') else None
    if m: z=float(m[1])
    if seq and l.startswith('G1 ') and re.search(r' E\d*\.?\d+',l) and re.search(r' [XY]',l) and 'tower' not in typ:
        s=seq[-1]
        if not s or s[-1][0]!=tool: s.append([tool,z,z,set()])
        s[-1][1]=min(s[-1][1],z); s[-1][2]=max(s[-1][2],z); s[-1][3].add(typ.split()[0][:3])
c=collections.Counter(len(s) for s in seq); print('tool blocks per layer',dict(c))
prev=None;same=0
for s in seq:
    if prev and s and s[0][0]==prev: same+=1
    if s: prev=s[-1][0]
print('layers that start with the loaded tool',same,'of',len(seq))
for i in list(range(int(sys.argv[2]),int(sys.argv[2])+4)): print(i+1,' '.join(f"T{t}[{a:.2f}-{b:.2f} {','.join(sorted(k))}]" for t,a,b,k in seq[i]))
