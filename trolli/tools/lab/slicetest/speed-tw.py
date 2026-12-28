import re,sys,collections
for f in sys.argv[1:]:
    x=y=0.;typ='';r=0.;lay=0;c=collections.Counter();ex={};mark=''
    for n,l in enumerate(open(f,errors='replace'),1):
        if l.startswith(';TYPE:'): typ=l[6:].strip()
        elif l.startswith(';LAYER_CHANGE'): lay+=1
        elif l.startswith('; ') and len(l)<60 or l.startswith(';---') : mark=l.strip()
        elif 'CP ' in l: mark=l.strip()
        if l.startswith('G1 '):
            a={k:float(v) for k,v in re.findall(r' ([XYE])(-?[\d.]+)',l.split(';')[0])}
            nx,ny=a.get('X',x),a.get('Y',y);e=a.get('E',0.);d=((nx-x)**2+(ny-y)**2)**.5
            if e<0:r-=e
            elif e>0:r=max(0,r-e)
            if d>5 and e<=0 and r<.1 and typ=='Prime tower':
                c[mark]+=1; ex.setdefault(mark,(n,lay,round(d,1)))
            x,y=nx,ny
    print(f); 
    for k,v in c.most_common(8): print('  ',v,k,ex[k])
