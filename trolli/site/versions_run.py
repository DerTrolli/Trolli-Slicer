# versions_run.py <out.json>: on the build server, in ~/lab/build/snapmaker-orca. Every version slices the same projects in turns, 8 cores, one program at a time.
# Time: until the G-code file is finished, as in all other series (closing the program takes the original 1.4 s more with the large model).
# Memory: the most the program itself used (VmHWM), as in the comparison of the slicers.
import subprocess,sys,json,os,re
B=os.path.expanduser('~/lab/build/snapmaker-orca'); out=sys.argv[1]
A={'original':'/work/slicetest/stock/files','0.5.0':'/work/build-dir-050/files','0.5.1':'/work/build-dir-051/files','0.5.2':'/work/build-dir-052/files','0.5.3':'/work/build-dir/files'}   # the finished packages
P=[('g-3-1-standard',1,'One very detailed model (3.4 million triangles)','Ein sehr feines Modell (3,4 Mio. Dreiecke)'),('mybenchies',0,'Four Benchies with colour gradients','Vier Benchys mit Farbverlauf'),('q-s100',1,'100 Benchies in one colour','100 Benchys in einer Farbe'),('q-g100',0,'100 Benchies with a colour gradient','100 Benchys mit Farbverlauf')]
RUN='''import resource,subprocess,time,sys,glob,os
t=time.time(); p=subprocess.run(sys.argv[1:],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL); g=glob.glob("/tmp/o/*.gcode"); print("RES",p.returncode if g else 9,round((os.stat(g[0]).st_mtime if g else t)-t,3),resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss//1024)'''
def one(v,p):
    R='/work/others/prusa/fp/runtime/org.gnome.Platform/x86_64/50/active/files'
    box=f'exec bwrap --bind {R} /usr --symlink usr/lib /lib --symlink usr/lib64 /lib64 --symlink usr/bin /bin --ro-bind {A[v]} /app --proc /proc --dev /dev --tmpfs /tmp --bind /work /work --dir /etc --ro-bind {R}/etc/fonts /etc/fonts --setenv LC_ALL C.UTF-8 --setenv HOME /tmp --setenv LD_LIBRARY_PATH /app/lib:/app/bin:/app/usr/lib python3 -c \'{RUN}\' /app/bin/snapmaker-orca --datadir /tmp/d --slice 0 --outputdir /tmp/o /work/slicetest/proj/{p}.3mf'
    q=subprocess.run(['nice','-n','5','podman','run','--rm','--name','versions-run','--privileged','--network=none','--memory=20g','-v',B+':/work','ghcr.io/flathub-infra/flatpak-github-actions:gnome-49','taskset','-c','0-7','bash','-c',box],capture_output=True,text=True)
    m=re.search(r'RES (-?\d+) ([\d.]+) (\d+)',q.stdout)
    if not m: print(q.stderr[-400:])
    return (int(m[1]),float(m[2]),int(m[3])) if m else (1,0,0)
D={p[0]:{} for p in P}
for r in range(3):
    for p,o,_,_ in P:
        for v in A:
            if v=='original' and not o or r==2 and min(a[0] for a in D[p][v])>30: continue
            x,s,m=one(v,p); print(r+1,p,v,'exit',x,s,'s',m,'MB',flush=True)
            if x==0: D[p].setdefault(v,[]).append((s,m))
json.dump(dict(rounds=2,names=list(A),raw=D,projects=[dict(en=e,de=d,v={v:[round(min(a[0] for a in q),2),min(a[1] for a in q)] for v,q in D[p].items()},**({} if o else {'note':dict(en='The original has no gradients of this kind.',de='Das Original hat keine solchen Verläufe.')})) for p,o,e,d in P]),open(out,'w'),ensure_ascii=False)
