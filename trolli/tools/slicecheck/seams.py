# Lists every outer/inner wall piece: start, end, how it starts (travel, unretract), how it ends (wipe, tool change), and
# whether another tool's piece in the same layer begins or ends at the same place (= colour joint in the wall).
import sys,re,math,collections
def parse(fn):
    x=y=z=0.;e_abs=False;tool=0;typ=None;layer=0;pieces=[];cur=None;wipe=False;feed=0;tc_since=False;ret=0.;lastprime=0.;height=0
    for l in open(fn,errors='replace'):
        l=l.rstrip()
        if l.startswith(';'):
            if l.startswith(';TYPE:'): typ=l[6:]; 
            elif l==';LAYER_CHANGE': layer+=1
            elif l==';WIPE_START':
                wipe=True
                if cur: pieces.append(cur); cur['end']='wipe'; last=cur; cur=None; last['wipe']=0.
                else: last=None
            elif l==';WIPE_END': wipe=False
            elif l.startswith(';HEIGHT:'): height=float(l[8:])
            if l.startswith(';TYPE') and cur: pieces.append(cur); cur=None
            continue
        m=re.match(r'T(\d+)\b',l)
        if m: tool=int(m[1]); tc_since=True; continue
        if not re.match(r'G[0123]\b',l): continue
        p={k:float(v) for k,v in re.findall(r'([XYZEFIJ])(-?\d*\.?\d+)',l.split(';')[0])}
        nx,ny,nz=p.get('X',x),p.get('Y',y),p.get('Z',z); d=math.hypot(nx-x,ny-y); e=p.get('E',0.)
        if 'F' in p: feed=p['F']
        if e>0 and d>1e-6 and typ in('Outer wall','Inner wall') and not wipe:
            if cur is None: cur=dict(type=typ,layer=layer,tool=tool,start=(x,y),z=nz,len=0.,e=0.,prime=lastprime,after_tc=tc_since,end='cut',wipe=0.,feed=feed,h=height,pts=[(x,y)]); tc_since=False
            cur['len']+=d; cur['e']+=e; cur['stop']=(nx,ny); cur['pts'].append((nx,ny))
        elif e>0 and d<=1e-6: lastprime=e
        else:
            if wipe and pieces and pieces[-1]['end']=='wipe': 
                pieces[-1]['wipe']+=d
            if cur and d>1e-6: pieces.append(cur); cur=None
        x,y,z=nx,ny,nz
    if cur: pieces.append(cur)
    return pieces
if __name__=='__main__':
    for fn in sys.argv[1:]:
        P=parse(fn); print('\n##',fn.split('/')[-1] if len(sys.argv)<4 else '/'.join(fn.split('/')[-3:]))
        for t in ('Outer wall','Inner wall'):
            Q=[p for p in P if p['type']==t and 'stop' in p]
            closed=[p for p in Q if math.dist(p['start'],p['stop'])<0.5 and p['len']>3]; op=[p for p in Q if p not in closed]
            by=collections.defaultdict(list)
            for p in Q: by[p['layer']].append(p)
            joints=[];
            for lay,ps in by.items():
                for a in ps:
                    if a in closed: continue
                    for end in('start','stop'):
                        best=None
                        for b in ps:
                            if b['tool']==a['tool']: continue
                            for be in('start','stop'):
                                d=math.dist(a[end],b[be])
                                if best is None or d<best: best=d
                        if best is not None: joints.append(best)
            near=[j for j in joints if j<1.0]
            med=lambda v: sorted(v)[len(v)//2] if v else None
            print(f"{t}: pieces {len(Q)}, closed loops {len(closed)}, open pieces {len(op)}; open ends with other colour within 1 mm: {len(near)}, median gap {med(near)}; short (<3 mm) {sum(p['len']<3 for p in op)}; median length {med([p['len'] for p in op])}; prime {collections.Counter(round(p['prime'],2) for p in op).most_common(3)}; wipe length median {med([p['wipe'] for p in op])}; ends {collections.Counter(p['end'] for p in op)}")
