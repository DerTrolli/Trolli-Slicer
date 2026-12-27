import sys,re,difflib,subprocess,os
root='bench/d52'
num=re.compile(r'([XYZEFIJ])(-?\d*\.?\d+)')
def mv(l): return {k:float(v) for k,v in num.findall(l)}
tot={}
for t in sorted(os.listdir(root+'/051')):
    if 'lightning' in t: continue
    a,b=(f'{root}/{v}/{t}/plate_1.gcode' for v in ('051','052'))
    p=subprocess.run(['diff','-U0',a,b],capture_output=True,text=True).stdout.split('\n')
    hunks=[];cur=None
    for l in p:
        if l.startswith('@@'): cur=([],[]);hunks.append(cur)
        elif cur is None: continue
        elif l.startswith('-'): cur[0].append(l[1:])
        elif l.startswith('+'): cur[1].append(l[1:])
    small=big=0;mx=0;me=0;ex=[];other=0
    for o,n in hunks:
        g=[x for x in o+n if x.startswith('G')]
        if not g:
            other+=1;continue
        ok=len(o)==len(n); d=e=0
        if ok:
            for x,y in zip(o,n):
                if not(x.startswith('G') and y.startswith('G')): 
                    if x!=y: ok=False
                    continue
                m,k=mv(x),mv(y)
                if m.keys()!=k.keys(): ok=False;break
                for q in m:
                    if q in 'XYIJ': d=max(d,abs(m[q]-k[q]))
                    if q=='E': e=max(e,abs(m[q]-k[q]))
                    if q in 'ZF' and m[q]!=k[q]: ok=False
        if ok and d<=0.0021: small+=1;mx=max(mx,d);me=max(me,e)
        else: big+=1; ex.append((len(o),len(n),round(d,3)))
    print(f'{t:24s} tiny {small:4d} (max {mx:.3f} mm, E {me:.5f})  moved {big:4d}  other {other}  {ex[:4]}',flush=True)
