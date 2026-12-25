# aircut.py file.gcode...: walls and bridges over open air (plain Python). Two faults are reported:
#   ends in the air   a printed line stops or starts more than 0.6 mm away from anything below: two filaments meet in the air
#   thin over air     a wall crosses 1.5 mm of air or more in a pass that is thinner than the layer
# "Below" is the layer below and, for the upper pass of a layer, the lower pass where that one has something below it itself.
# Every object is compared with its own layer below, its first layer lies on the bed or a raft. So printing by object works as well.
# Without names of objects (label_objects off) a layer that is lower than the one before starts a new object.
# Not every hit is a fault: the first layer of a cap on a stem hangs in the air as well. Compare two files, or look at the places.
import sys,re,math,collections
P=5; W=2000 # cells per mm, cells per row
num=re.compile(r'([XYZE])(-?\d*\.?\d+)')
def disk(r):
    n=int(math.ceil(r*P)); a=range(-n,n+1); return [i*W+j for i in a for j in a if i*i+j*j<=(r*P)**2+.3]
D=disk(.25);D2=disk(.6)
def samp(p):
    o=[]
    for (a,b),(c,d) in zip(p,p[1:]):
        n=max(1,int(math.hypot(c-a,d-b)/.2))
        o+=[(a+(c-a)*i/n,b+(d-b)*i/n) for i in range(n)]
    return o+[p[-1]]
def read(f):
    x=y=z=0.;tool=0;typ='';obj=None;h=.2;lay=0;runs=[];cur=None;lz=0;lh={}
    for l in open(f,errors='replace'):
        if l[0]=='G' and l[1] in '0123' and l[2]==' ':
            d=dict(num.findall(l.split(';')[0])); nx=float(d.get('X',x));ny=float(d.get('Y',y));z=float(d.get('Z',z));e=float(d.get('E',0))
            if e>0 and (nx,ny)!=(x,y) and typ not in('Prime tower','Custom','Skirt','Brim'):
                if cur is None: cur=[lay,z,h,tool,typ,obj,[(x,y)]]; runs.append(cur)
                cur[6].append((nx,ny))
                if h>cur[2]: cur[2]=h
            elif (nx,ny)!=(x,y) or e<0: cur=None
            x,y=nx,ny
        elif l[0]==';':
            if l.startswith(';LAYER_CHANGE'): lay+=1;cur=None
            elif l.startswith(';Z:'): nz=float(l[3:]); lh[lay]=nz-lz; lz=nz
            # an overhang is a part of its wall, not a new line
            elif l.startswith(';TYPE:'):
                t=l[6:].strip()
                if not(t.endswith('wall') and typ.endswith('wall')): cur=None
                typ=t
            elif l.startswith(';HEIGHT:'): h=float(l[8:])
        elif l[0]=='T' and l[1:].strip().isdigit(): tool=int(l[1:]);cur=None
        elif l.startswith('EXCLUDE_OBJECT_START'): obj=l.split('NAME=')[1].strip();cur=None
        elif l.startswith('EXCLUDE_OBJECT_END'): obj=None;cur=None
    return runs,lh
def check(f):
    runs,lh=read(f); bylay=collections.defaultdict(list)
    for r in runs: bylay[r[0],r[5]].append(r)
    last={};tot=collections.Counter();ends=[];thin=[]
    for L,obj in sorted(bylay,key=lambda k:(k[0],k[1] or '')):
        top=max(r[1] for r in bylay[L,obj]); prev,was=last.get(obj,(None,0.))
        if prev is None or top<was-.005: prev=None
        cur=set();carried=set();below=set(prev or ());zz=None
        for r in sorted(bylay[L,obj],key=lambda r:r[1]):
            if zz is not None and r[1]>zz+.005: below|=carried # the lower pass of the same layer carries the upper one
            zz=r[1]; s=samp(r[6]); ix=[round(a*P)*W+round(b*P) for a,b in s]
            air=[c not in below for c in ix]
            for d in D: cur.update([c+d for c in ix]); carried.update([c+d for c,a in zip(ix,air) if not a])
            if prev is None or not(r[4].endswith('wall') or r[4]=='Bridge'): continue
            wall='wall' if r[4].endswith('wall') else r[4]
            for e in(0,-1):
                if air[e] and not any(ix[e]+d in below for d in D2):
                    k=air[::-1] if e else air; n=k.index(False) if False in k else len(k)
                    tot[wall+' ends in the air']+=1; ends.append((round(n*.2,1),r[5],round(r[1],2),r[3],[round(v,1) for v in s[e]],round(len(s)*.2,1)))
            if wall=='wall' and r[2]<.9*lh.get(L,.2):
                n=m=0
                for a in air: n=n+1 if a else 0; m=max(m,n)
                if m*.2>=1.5: tot['thin over air']+=1; thin.append((round(m*.2,1),r[5],round(r[1],2),r[3],[round(v,1) for v in s[len(s)//2]],round(r[2],3)))
        last[obj]=(cur,top)
    print(f,dict(tot))
    for name,l in(('ends in the air (mm of air, object, z, tool, place, length)',ends),('thin over air (mm of air, object, z, tool, place, height)',thin)):
        if l: print(' ',name)
        g=collections.defaultdict(list)
        for t in l: g[t[1],t[2]].append(t)
        for k,v in sorted(g.items(),key=lambda t:-max(t[1])[0])[:12]: print('   %3d'%len(v),k,max(v,key=lambda t:t[0]))
for f in sys.argv[1:]: check(f)
