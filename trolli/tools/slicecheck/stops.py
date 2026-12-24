# Real stops (no plastic before or after) by where they are: outer or inner wall, per object position; and length of each uninterrupted line.
import sys,re,math,collections
def lines(fn):
    x=y=z=0.;typ='';tool=0;layer=0;cur=None;out=[]
    for l in open(fn,errors='replace'):
        if l[0]==';':
            if l.startswith(';TYPE:'):typ=l[6:].strip()
            elif l.startswith(';LAYER_CHANGE'):layer+=1
            continue
        m=re.match(r'T(\d+)\b',l)
        if m:
            tool=int(m[1]);continue
        if not re.match(r'G[0123]\b',l):continue
        p={k:float(v) for k,v in re.findall(r'([XYZE])(-?\d*\.?\d+)',l.split(';')[0])}
        nx,ny,nz=p.get('X',x),p.get('Y',y),p.get('Z',z);d=math.hypot(nx-x,ny-y);e=p.get('E',0.)
        if d>1e-6 and e>0:
            if cur is None:cur=dict(a=typ,start=(x,y),len=0.,outer=0.,layer=layer,tool=tool,z=z);out.append(cur)
            cur['len']+=d;cur['b']=typ;cur['stop']=(nx,ny)
            if typ=='Outer wall':cur['outer']+=d
        elif d>1e-6 or e!=0: cur=None
        x,y,z=nx,ny,nz
    return [c for c in out if c['a'] in('Outer wall','Inner wall','Overhang wall')]
if __name__=='__main__':
    import statistics as st
    for fn in sys.argv[1:]:
        L=lines(fn);print('\n##',fn.split('/')[-2])
        # objects = clusters of start points in x,y
        C=[]
        for c in L:
            for k in C:
                if k[0]-3<c['start'][0]<k[1]+3 and k[2]-3<c['start'][1]<k[3]+3:
                    k[0]=min(k[0],c['start'][0]);k[1]=max(k[1],c['start'][0]);k[2]=min(k[2],c['start'][1]);k[3]=max(k[3],c['start'][1]);k[4].append(c);break
            else:C.append([c['start'][0]]*2+[c['start'][1]]*2+[[c]])
        for k in sorted(C,key=lambda k:(k[0],k[2])):
            if len(k[4])<50:continue
            o=[c for c in k[4] if c['outer']>0];op=[c for c in o if math.dist(c['start'],c['stop'])>.5 or c['len']<3]
            s=sum((c['a']!='Inner wall')+(c['b']!='Inner wall') for c in op)
            print('x %.0f-%.0f y %.0f-%.0f: lines %d; with outer wall %d (open %d); stops ON the outer wall %d; median length %.1f mm, shorter than 5 mm: %d'%(*k[:4],len(k[4]),len(o),len(op),s,st.median([c['len'] for c in o]) if o else 0,sum(c['len']<5 for c in o)))
