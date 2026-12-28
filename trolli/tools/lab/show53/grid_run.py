#!/usr/bin/env python3
# grid_run.py <show folder> <slicers a,b> <cores 1,2,4,8> <rounds> <regex> [limit s]: every slicer on the same base system, one after another; rows in grid.db
import sys,os,json,re,subprocess,sqlite3,time,shutil,collections,zipfile,gzip
B=os.path.abspath(sys.argv[1]); ROOT=os.path.dirname(B); SL=sys.argv[2].split(','); CO=[int(q) for q in sys.argv[3].split(',')]; ROUNDS=int(sys.argv[4]); RX=re.compile(sys.argv[5]); LIMIT=int(sys.argv[6]) if len(sys.argv)>6 else 300
G=B+'/grid'; W='/work/'+os.path.basename(B); IMG='ghcr.io/flathub-infra/flatpak-github-actions:gnome-49'; TESTS=[t for t in json.load(open(G+'/grid.json')) if RX.search(t['name'])]
db=sqlite3.connect(B+'/grid.db',timeout=60); db.executescript('''pragma journal_mode=wal; create table if not exists runs(id integer primary key,level int,triangles int,copies int,kind text,slicer text,cores int,round int,exit int,seconds real,cpu real,ram_mb int,bytes int,layers int,filament_g real,extruded text,md5 text,message text,at text);''')
CPU={1:'0',2:'0-1',4:'0-3',8:'0-7'}
INNER='''import subprocess,os,resource,time,sys,json,glob
o,cores,lim=sys.argv[1:4]; cmd=json.loads(sys.argv[4]); t0=time.time_ns()
with open(o+'/log.txt','wb') as f:
    p=subprocess.Popen(['taskset','-c',cores]+cmd,stdout=f,stderr=f)
    try: r=p.wait(float(lim))
    except subprocess.TimeoutExpired: p.kill(); p.wait(); r=-99
e=time.time_ns(); g=glob.glob(o+'/*.gcode'); w=os.stat(g[0]).st_mtime_ns if g else e; u=resource.getrusage(resource.RUSAGE_CHILDREN)
open(o+'/res.txt','w').write('%d %.3f %.3f %d'%(r,(w-t0)/1e9,u.ru_utime+u.ru_stime,u.ru_maxrss//1024))
'''
open(B+'/ginner.py','w').write(INNER)
def orca(b,extra=[]): return lambda t,o,c:[b,'--datadir','/tmp/d','--slice','0','--outputdir',o,'--debug','2',W+'/grid/'+t['name']+('' if not extra else extra[0])+'.3mf']
def prusa(t,o,c): return ['/app/bin/prusa-slicer','-g','--datadir','/tmp/d','--load',W+'/set/prusa-%s.ini'%t['kind'],'--threads',str(c),'--dont-arrange','--output',o+'/a.gcode',W+'/grid/g-%d-%d.3mf'%(t['level'],t['copies'])]
def cura(t,o,c):   # all settings on the command line: the engine alone skips some of them in the file; it has to be started from / and has its own way of placing models (from the middle of the bed)
    v=json.load(open(B+'/set/cura-%s.json'%t['kind'])); S=[]
    for k,x in v.items():
        if isinstance(x,(dict,)) or x is None or k.endswith('gcode'): continue
        S+=['-s','%s=%s'%(k,str(x).lower() if isinstance(x,bool) else json.dumps(x) if isinstance(x,list) else x)]
    a=['env','-C','/','LD_LIBRARY_PATH=/app','CURA_ENGINE_SEARCH_PATH=%s/set:/app/share/cura/resources/definitions:/app/share/cura/resources/extruders'%W,'/app/CuraEngine','slice','-m%d'%c,'-j',W+'/set/cura-%s.def.json'%t['kind']]+S+['-o',o+'/a.gcode','-e0']+S
    for i in range(t['copies']): a+=['-l',W+'/grid/bunny%d.stl'%t['level'],'-s','mesh_position_x=%g'%((i%5-(min(5,t['copies'])-1)/2)*47),'-s','mesh_position_y=%g'%((i//5-(t['copies']-1)//5/2)*47)]
    return a
CMD={'trolli053':orca('/app/bin/snapmaker-orca'),'original':orca('/app/bin/snapmaker-orca'),'trolli':orca('/app/bin/snapmaker-orca'),'orca':orca('/app/bin/orca-slicer',['.orca']),'bambu':orca('/app/bin/bambu-studio',['.bambu']),'prusa':prusa,'cura':cura}
def gcode(f):
    import hashlib
    h=hashlib.md5(); ty=''; E=collections.Counter(); ly=set(); z=''; nl=0; ab=False; last=0.
    for l in open(f,'rb'):
        if l[:1]==b';':
            if l.startswith(b';TYPE:'): ty=l[6:].strip().decode()
            elif l.startswith((b'; FEATURE:',)): ty=l[10:].strip().decode()
            elif l.startswith((b';LAYER_CHANGE',b'; CHANGE_LAYER',b';LAYER:')): nl+=1
            continue
        h.update(l)
        if l.startswith(b'M82'): ab=True
        elif l.startswith(b'M83'): ab=False
        elif l.startswith(b'G92') and b'E' in l: last=float(l.split(b'E')[1].split()[0])
        elif l[:3] in(b'G1 ',b'G2 ',b'G3 ',b'G0 '):
            q=l.split(b';')[0]; i=q.find(b'E')
            if i>0:
                e=float(q[i+1:].split()[0]); d=e-last if ab else e; last=e
                if d>0 and (b'X' in q or b'Y' in q): E[ty]+=d
    return nl,{k:round(v,1) for k,v in E.items()},h.hexdigest()
def run(t,s,c,r):
    n='%s-%s-%d'%(t['name'],s,c); o='%s/gout/%s'%(B,n); shutil.rmtree(o,ignore_errors=True); os.makedirs(o); O=W+'/gout/'+n; name='grid-%d'%os.getpid()
    try: subprocess.run(['podman','run','--rm','--name',name,'--privileged','--network=none','--memory=22g','--memory-swap=22g','-v',ROOT+':/work',IMG,'/work/show53/box.sh',s,'python3',W+'/ginner.py',O,CPU[c],str(LIMIT),json.dumps(CMD[s](t,O,c))],stdout=subprocess.DEVNULL,stderr=open(o+'/err.txt','w'),timeout=LIMIT+90)
    except subprocess.TimeoutExpired: subprocess.run(['podman','kill',name],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    x,sec,cpu,ram=open(o+'/res.txt').read().split() if os.path.exists(o+'/res.txt') else (-1,0,0,0); x=int(x); g=[q for q in os.listdir(o) if q.endswith('.gcode')]
    L=open(o+'/log.txt',errors='replace').read() if os.path.exists(o+'/log.txt') else ''; g=[q for q in g if os.path.getsize(o+'/'+q)]; msg='' if g else 'no result after %d s'%LIMIT if x==-99 else 'stopped (memory?)' if x in(-9,-1) else L.strip()[-1200:]
    ly,E,h=gcode(o+'/'+g[0]) if g else (None,{},None); by=os.path.getsize(o+'/'+g[0]) if g else None; mm=sum(v for v in E.values())
    db.execute('insert into runs(level,triangles,copies,kind,slicer,cores,round,exit,seconds,cpu,ram_mb,bytes,layers,filament_g,extruded,md5,message,at) values(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)',(t['level'],t['triangles']//t['copies'],t['copies'],t['kind'],s,c,r,x,float(sec),float(cpu),int(ram),by,ly,round(mm*2.40528*1.32/1000,2),json.dumps(E),h,msg,time.strftime('%F %T'))); db.commit()
    os.makedirs(B+'/logs/grid',exist_ok=True); os.makedirs(B+'/gcode',exist_ok=True)   # between two runs, so it costs no measured time
    if L: gzip.open('%s/logs/grid/%s-r%d.log.gz'%(B,n,r),'wt',3).write(L)
    z='%s/gcode/%s-%s.gcode.gz'%(B,t['name'],s)   # the G-code once per project and slicer
    if g and not os.path.exists(z):
        with open(o+'/'+g[0],'rb') as f, gzip.open(z+'.new','wb',3) as q: shutil.copyfileobj(f,q,1<<20)
        os.rename(z+'.new',z)
    if not os.environ.get('KEEP'): shutil.rmtree(o,ignore_errors=True)
    return x,float(sec),int(ram),ly,round(mm*2.40528*1.32/1000,2)
for i,t in enumerate(TESTS):
    for c in CO:
        out={}
        for r in range(1,ROUNDS+1):
            done={q for q, in db.execute('select slicer from runs where level=? and copies=? and kind=? and cores=? and round=?',(t['level'],t['copies'],t['kind'],c,r))}
            for s in (SL if (r+i)%2 else SL[::-1]):
                if s in done: continue
                if r>1 and db.execute('select 1 from runs where level=? and copies=? and kind=? and cores=? and slicer=? and round=1 and layers is null',(t['level'],t['copies'],t['kind'],c,s)).fetchone(): continue
                if r>1 and (c!=8 or os.path.exists('%s/gcode/%s-%s.gcode.gz'%(B,t['name'],s))) and db.execute('select 1 from runs where level=? and copies=? and kind=? and cores=? and slicer=? and round=1 and layers>0 and seconds>20',(t['level'],t['copies'],t['kind'],c,s)).fetchone(): continue   # long runs differ by 0.6 % (at most 3.2 %) from one time to the next: once is enough
                h=db.execute('select level,copies,cores from runs where slicer=? and kind=? and exit=-99 and level<=? and copies<=? and cores>=? limit 1',(s,t['kind'],t['level'],t['copies'],c)).fetchone()
                if h:   # an easier project already took too long
                    db.execute('insert into runs(level,triangles,copies,kind,slicer,cores,round,exit,message,at) values(?,?,?,?,?,?,?,?,?,?)',(t['level'],t['triangles']//t['copies'],t['copies'],t['kind'],s,c,r,-98,'not run: over %d s already with level %d, %d copies, %d cores'%(LIMIT,*h),time.strftime('%F %T'))); db.commit(); continue
                if r>1 and not out.get(s,(0,0,0,1))[3]: continue   # no G-code in the first round
                q=run(t,s,c,r); out[s]=min(out.get(s,q),q,key=lambda z:z[1])
        print('%d/%d %-20s %d cores  '%(i+1,len(TESTS),t['name'],c)+'  '.join('%s %.2fs %dMB L%s %sg%s'%(s,*q[1:],'' if q[0]==0 else ' EXIT %d'%q[0]) for s,q in out.items()),flush=True)
print('GRIDDONE')
