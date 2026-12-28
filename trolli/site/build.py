# build.py <grid of all slicers> <grid of the new version> <versions.json> [out folder]: writes index.html and tests-0.5.2.html
# The other slicers come from the first series, Trolli Slicer (`trolli053`) from the second. The fastest run counts.
import sqlite3,json,sys,os,io,base64,re,gzip,tempfile,shutil
from PIL import Image
H=os.path.dirname(os.path.abspath(__file__)); old,new,ver=sys.argv[1:4]; out=sys.argv[4] if len(sys.argv)>4 else H; os.makedirs(out,exist_ok=True)
def rows(p):
    t=None
    if p.endswith('.gz'): t=tempfile.NamedTemporaryFile(suffix='.db'); shutil.copyfileobj(gzip.open(p),t); t.flush(); p=t.name
    return sqlite3.connect(p).execute('select level,copies,kind,slicer,cores,exit,seconds,ram_mb,layers from runs').fetchall()
R={}
def take(q,name,want):
    for l,c,k,s,co,x,sec,ram,ly in q:
        if s==want: R.setdefault('%d-%d-%s-%d'%(l,c,k,co),{}).setdefault(name,[]).append((x,sec,ram,ly))
O=rows(old); N=rows(new)
for s in('original','orca','bambu','prusa','cura'): take(O,s,s)
take(N,'trolli','trolli053')
G={}
for key,v in R.items():
    if 'trolli' not in v: continue
    for s,q in v.items():
        ok=[a for a in q if a[3]]
        G.setdefault(key,{})[s]=[round(min(a[1] for a in ok),2),min(a[2] for a in ok)] if ok else [None,None,None,'time' if any(a[0] in(-99,-98) for a in q) else 'fail']
im=Image.open(H+'/../docs/prints/2026-12-24-cubes-side.jpg').convert('RGB').crop((40,90,1360,1000)).resize((1160,800),Image.LANCZOS)
b=io.BytesIO(); im.save(b,'JPEG',quality=82,optimize=True,progressive=True)   # no EXIF
d=dict(grid=G,versions=json.load(open(ver)),ver=dict(original='2.4.3',orca='2.5.5',bambu='2.9.2',prusa='2.9.8',cura='5.14.1'))
h=open(H+'/page.html',encoding='utf-8').read()
for a,x in(('/*PHOTO*/','data:image/jpeg;base64,'+base64.b64encode(b.getvalue()).decode()),('/*VERSIONS*/',open(H+'/versions.js',encoding='utf-8').read().strip()),('/*DATA*/',json.dumps(d,separators=(',',':')).replace('</','<\\/'))):
    assert h.count(a)==1,a; h=h.replace(a,x)
open(out+'/index.html','w',encoding='utf-8').write(h)
s=open(H+'/../docs/performance/slicer-comparison-0.5.2.html',encoding='utf-8').read(); s,n=re.subn(r'<link[^>]*fonts\.googleapis[^>]*>\n?','',s); assert n==1 and 'googleapis' not in s
open(out+'/tests-0.5.2.html','w',encoding='utf-8').write(s)
print(len(G),'jobs,',len(h)//1024,'KB')
