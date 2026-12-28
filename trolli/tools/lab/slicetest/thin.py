import re,sys,collections
f=sys.argv[1]; x=y=z=0.;typ='';h=0;lay=0;tool=None;tot=collections.Counter();inn=collections.Counter();l4=collections.OrderedDict();ch=0;ret=0;t='';un=0;trav=0;r=0.;stk=0
for l in open(f):
    if l.startswith(';LAYER_CHANGE'): lay+=1
    elif l.startswith(';TYPE:'): typ=l[6:].strip()
    elif l.startswith(';HEIGHT:'): h=float(l[8:])
    elif 'estimated printing time' in l: t=l.split('=')[1].strip()
    m=re.match(r'T(\d)\b',l)
    if m and m[1]!=tool: tool=m[1]; ch+=1
    if not l.startswith('G1 '): continue
    a={k:float(v) for k,v in re.findall(r'\s([XYZE])(-?[\d.]+)',l.split(';')[0])}
    nx,ny=a.get('X',x),a.get('Y',y); de=a.get('E',0.); d=((nx-x)**2+(ny-y)**2)**.5; z=a.get('Z',z)
    if de<0: r-=de
    if de>0:
        if d==0 and r>1: ret+=1
        r=max(0,r-de)
    if d>0 and de<=0 and lay: trav+=d
    if d>0 and de>0:
        if trav>3 and r<.1 and typ!='Prime tower': un+=1
        trav=0
        if lay and 'tower' not in typ:
            b='<0.05' if h<.05 else '<0.08' if h<.08 else '<0.19' if h<.19 else 'full'
            tot[b]+=d
            if 'nfill' in typ or 'olid' in typ: inn[b]+=d
            if lay==4: k=(tool,round(z,2)); l4.setdefault(k,[0,set()]); l4[k][0]+=d; l4[k][1].add(typ.split()[0])
    x,y=nx,ny
s=sum(tot.values())
print(f.split('/')[-2] if '/' in f else f,'| time',t,'| changes',ch,'| pulled back',ret,'| hops without',un,'|',{k:'%.1f%%'%(100*tot[k]/s) for k in ('<0.05','<0.08','<0.19','full')})
if len(sys.argv)>2:
    c=collections.OrderedDict()
    for (tl,zz),(d,ty) in l4.items(): c.setdefault(tl,[]).append((zz,round(d)))
    for k,v in c.items(): print('  layer 4 tool',k,'heights',min(v)[0],'-',max(v)[0],'mm of line',sum(q[1] for q in v))
