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
SITE=os.environ.get('SITE','https://trollislicer.troll-it.de/')   # address of the page, for previews in messengers
d=dict(grid=G,versions=json.load(open(ver)),ver=dict(original='2.4.3',orca='2.5.5',bambu='2.9.2',prusa='2.9.8',cura='5.14.1'))
# ---- files to download: small ones lie next to the page, large ones on GitHub
import zipfile
K=H+'/../testkit/results'; os.makedirs(out+'/data',exist_ok=True)
with gzip.open(K+'/trolli-results.sqlite.gz') as a, open(out+'/data/trolli-results.sqlite','wb') as z: shutil.copyfileobj(a,z)
db=sqlite3.connect('file:%s?mode=ro'%os.path.abspath(out+'/data/trolli-results.sqlite'),uri=True); import csv
with zipfile.ZipFile(out+'/data/trolli-results-csv.zip','w',zipfile.ZIP_DEFLATED) as z:
    for t, in db.execute("select name from sqlite_master where type='table'").fetchall():
        q=db.execute('select * from '+t); f=io.StringIO(); w=csv.writer(f); w.writerow([c[0] for c in q.description]); w.writerows(q); z.writestr(t.replace('_','-')+'.csv',f.getvalue())
runs=sum(db.execute('select count(*) from '+t).fetchone()[0] for t in('difficult_runs','showcase_runs','comparison_runs','version_runs'))
open(out+'/cubes.jpg','wb').write(b.getvalue()); Image.open(H+'/../../resources/images/Snapmaker_Orca_192px.png').save(out+'/icon.png')
KIT='https://github.com/DerTrolli/Trolli-Slicer/releases/download/testkit-1/'; mb=lambda f:'%.1f MB'%(os.path.getsize(out+'/data/'+f)/1e6); de=lambda x:x.replace('.',',')
def item(u,e,g,s,x,y): return '<li><a href="%s"><b><span lang="en">%s</span><span lang="de">%s</span></b></a> (<span lang="en">%s</span><span lang="de">%s</span>)<br><span lang="en">%s</span><span lang="de">%s</span></li>'%(u,e,g,s,de(s),x,y)
FILES=''.join([item(KIT+'trolli-testkit.zip','Test kit','Testpaket',os.environ.get('KITSIZE','560 MB'),'All 1,404 projects as 3MF, the settings of each slicer, the program and all results.','Alle 1.404 Projekte als 3MF, die Einstellungen für jeden Slicer, das Programm und alle Ergebnisse.'),
 item('data/trolli-results-csv.zip','All results as tables','Alle Ergebnisse als Tabellen',mb('trolli-results-csv.zip'),'{:,} single runs with time, memory and layers. For Excel or LibreOffice.'.format(runs),'{:,} einzelne Läufe mit Zeit, Speicher und Schichten. Für Excel oder LibreOffice.'.format(runs).replace(',','.',1)),
 item('data/trolli-results.sqlite','All results as a database','Alle Ergebnisse als Datenbank',mb('trolli-results.sqlite'),'The same as an SQLite file.','Dasselbe als SQLite-Datei.'),
 item(KIT+'trolli-testlogs.zip','Raw logs','Rohe Protokolle',os.environ.get('LOGSIZE','116 MB'),'What every program wrote while slicing, and its memory and processor use every 20 ms.','Was jedes Programm beim Slicen geschrieben hat, dazu Speicher und Prozessorlast alle 20 ms.')])
h=open(H+'/page.html',encoding='utf-8').read().replace('/*SITE*/',SITE)
for a,x in(('/*FILES*/',FILES),('/*PHOTO*/','data:image/jpeg;base64,'+base64.b64encode(b.getvalue()).decode()),('/*VERSIONS*/',open(H+'/versions.js',encoding='utf-8').read().strip()),('/*DATA*/',json.dumps(d,separators=(',',':')).replace('</','<\\/'))):
    assert h.count(a)==1,a; h=h.replace(a,x)
open(out+'/index.html','w',encoding='utf-8').write(h)
s=open(H+'/../docs/performance/slicer-comparison-0.5.2.html',encoding='utf-8').read(); s,n=re.subn(r'<link[^>]*fonts\.googleapis[^>]*>\n?','',s); assert n==1 and 'googleapis' not in s
open(out+'/tests-0.5.2.html','w',encoding='utf-8').write(s)
print(len(G),'jobs,',len(h)//1024,'KB')
