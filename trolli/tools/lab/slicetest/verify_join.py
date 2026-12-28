import re,sys,math
F=sys.argv[1]
num=re.compile(r'([XYZEF])(-?\d*\.?\d+)')
x=y=0.;typ='';pieces=[];cur=None;visit=0
stats=dict(adj=0,later=0,adj_mm=0.,all_mm=0.,already=0,blocked=0,endonly=0);travel_retr=0;retr=0
def close():
    global cur
    if cur and len(cur['p'])>1: pieces.append(cur)
    cur=None
def beside(a,b,d=0.75):
    ax=[p[0] for p in a];ay=[p[1] for p in a];bx=[p[0] for p in b];by=[p[1] for p in b]
    if max(ax)+d<min(bx) or min(ax)-d>max(bx) or max(ay)+d<min(by) or min(ay)-d>max(by): return False
    def near(P,L):
        for (px,py) in P:
            for i in range(1,len(L)):
                x0,y0=L[i-1];x1,y1=L[i];dx=x1-x0;dy=y1-y0;l=dx*dx+dy*dy
                t=0 if l==0 else max(0,min(1,((px-x0)*dx+(py-y0)*dy)/l))
                if (px-x0-t*dx)**2+(py-y0-t*dy)**2<d*d: return True
        return False
    return near(a,b) or near(b,a)
def flush():
    global pieces
    P=pieces
    walls=('Inner wall','Outer wall','Overhang wall')
    used=set()
    for k,b in enumerate(P):
        if not(b['t'][0] in('Inner wall','Overhang wall') and 'Outer wall' in b['t']): continue
        s=b['p'][0]
        for j in range(k-1,-1,-1):
            a=P[j]
            if j in used or 'Outer wall' in a['t'] or not all(t in walls for t in a['t']): continue
            e=a['p'][-1];f=a['p'][0]
            if math.dist(f,s)<0.0025 and math.dist(e,s)>=0.0025:
                bl=any('Outer wall' in P[m]['t'] and beside(a['p'],P[m]['p']) for m in range(j+1,k))
                if bl: stats['blocked']+=1
                else:
                    used.add(j)
                    d=math.dist(P[k-1]['p'][-1],s)
                    stats['all_mm']+=d
                    if j==k-1: stats['adj']+=1;stats['adj_mm']+=d
                    else: stats['later']+=1
                break
            if math.dist(e,s)<0.0025: stats['endonly']+=1;used.add(j);break
    pieces=[]
for l in open(F):
    if l.startswith(';TYPE:'): typ=l[6:].strip();continue
    if l.startswith(';LAYER_CHANGE') or re.match(r'T\d',l) or l.startswith('EXCLUDE_OBJECT_START'): close();flush();continue
    if not l.startswith(('G1','G0','G2','G3')): continue
    d=dict(num.findall(l.split(';')[0]));nx=float(d.get('X',x));ny=float(d.get('Y',y));e=float(d.get('E',0))
    if 'E' in d and e<0 and not('X' in d or 'Y' in d): retr+=1
    if 'X' in d or 'Y' in d:
        if e>0:
            if cur is None: cur=dict(p=[(x,y)],t=[typ])
            if cur['t'][-1]!=typ: cur['t'].append(typ)
            cur['p'].append((nx,ny))
        else: close()
        x,y=nx,ny
close();flush();print(stats,'pure retracts',retr)
