# report.py <grid of all slicers> <grid of the new version>: the tables of COMPARISON-0.5.3.md. The fastest run of each counts.
import sqlite3,sys,gzip,tempfile,shutil,statistics as st,collections
def rows(p):
    if p.endswith('.gz'): t=tempfile.NamedTemporaryFile(suffix='.db',delete=False); shutil.copyfileobj(gzip.open(p),t); t.flush(); p=t.name
    d={}
    for l,c,k,s,co,sec,ram,ly in sqlite3.connect(p).execute('select level,copies,kind,slicer,cores,seconds,ram_mb,layers from runs'):
        if ly: a=d.setdefault((l,c,k,co,s),[9e9,9e9]); a[0]=min(a[0],sec); a[1]=min(a[1],ram)
    return d
O,N=rows(sys.argv[1]),rows(sys.argv[2]); K=sorted(q[:4] for q in N if q[4]=='trolli053')
S=[('trolli','Trolli Slicer 0.5.2'),('original','Snapmaker Orca 2.4.3'),('orca','OrcaSlicer 2.5.5'),('bambu','Bambu Studio 2.9.2'),('prusa','PrusaSlicer 2.9.8'),('cura','CuraEngine 5.14.1')]
p=lambda x:'%.0f %%'%(100*x)
for i,w in enumerate(('Time','Memory')):
    print('\n| %s | 1 copy | 5 copies | 25 copies |\n|---|---|---|---|'%w)
    for s,n in S:
        r=[]
        for c in(1,5,25):
            a=[1-N[k+('trolli053',)][i]/O[k+(s,)][i] for k in K if k[1]==c and k+(s,) in O]; r.append('%s (%s to %s), %d'%(p(st.median(a)),p(min(a)),p(max(a)),len(a)))
        print('| '+n+' | '+' | '.join(r)+' |')
for i,w in enumerate(('fastest','smallest')):
    for one in(True,False):
        k2=[k for k in K if (k[1]==1)==one]; b=collections.Counter(); first=0
        for k in k2:
            m=min((O[k+(s,)][i],n) for s,n in S[1:] if k+(s,) in O)
            if N[k+('trolli053',)][i]<=m[0]: first+=1
            else: b[m[1]]+=1
        print('\n%s, %s: Trolli Slicer %d of %d; else %s'%('one copy' if one else 'several copies',w,first,len(k2),dict(b)))
print('\n| One model, 8 cores | 53,000 | 211,000 | 843,000 | 3.4 million |\n|---|---|---|---|---|')
for s,n in [('trolli053','**Trolli Slicer 0.5.3**')]+S:
    D=N if s=='trolli053' else O; print('| '+n+' | '+' | '.join('%.2f s, %d MB'%tuple(D[(l,1,'standard',8,s)]) for l in range(4))+' |')
