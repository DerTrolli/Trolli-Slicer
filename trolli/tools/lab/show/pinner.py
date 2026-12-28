import subprocess,os,sys,time,json,glob,gzip,threading,pty,resource
o,cores,lim=sys.argv[1:4]; cmd=json.loads(sys.argv[4]); m,s=pty.openpty(); L=[]; U=[]; T=os.sysconf('SC_CLK_TCK'); t0=time.time_ns(); now=lambda:(time.time_ns()-t0)/1e9
p=subprocess.Popen(['taskset','-c',cores]+cmd,stdin=subprocess.DEVNULL,stdout=s,stderr=s,start_new_session=True); os.close(s)
def read():
    b=b''
    while 1:
        try: d=os.read(m,65536)
        except OSError: d=b''
        if not d: break
        t=now(); *q,b=(b+d).split(b'\n'); L.extend((t,x.rstrip(b'\r')) for x in q)
    if b: L.append((now(),b))
h=threading.Thread(target=read,daemon=True); h.start(); r=None; last={}
while r is None:
    r=p.poll(); t=now(); a=f=n=0; 
    for d in os.listdir('/proc'):
        if not d.isdigit(): continue
        try:
            st=open('/proc/%s/stat'%d).read().rpartition(')')[2].split()
            if int(st[3])!=p.pid: continue
            q=dict(x.split(':',1) for x in open('/proc/%s/status'%d).read().splitlines() if ':' in x)
            a+=int(q['RssAnon'].split()[0]); f+=int(q['RssFile'].split()[0])+int(q['RssShmem'].split()[0]); n+=int(st[17]); w=[0,0]
            try: i=dict(x.split(': ') for x in open('/proc/%s/io'%d).read().splitlines()); w=[int(i['rchar']),int(i['wchar'])]
            except OSError: pass
            last[d]=[(int(st[11])+int(st[12]))/T]+w
        except (OSError,KeyError,IndexError): pass
    c=[sum(v[k] for v in last.values()) for k in range(3)]; U.append('%.3f\t%.1f\t%.1f\t%.2f\t%d\t%.1f\t%.1f'%(t,a/1024,f/1024,c[0],n,c[1]/1e6,c[2]/1e6))
    if r is None:
        if t>float(lim): p.kill(); p.wait(); r=-99
        else: time.sleep(.02)
e=time.time_ns(); h.join(3); g=glob.glob(o+'/*.gcode'); w=os.stat(g[0]).st_mtime_ns if g else e; u=resource.getrusage(resource.RUSAGE_CHILDREN)
gzip.open(o+'/log.gz','wb').write(b'\n'.join(b'%.4f\t'%t+x for t,x in L)); open(o+'/use.tsv','w').write('\n'.join(U))
f=o+'/own-times.txt'
if os.path.exists(f): gzip.open(o+'/own.log.gz','wb').write(open(f,'rb').read()); os.remove(f)   # OrcaSlicer, see stamp.cpp: time of day in front; start.txt has the start in the same clock
if os.path.exists(o+'/own.txt'): os.remove(o+'/own.txt')
open(o+'/start.txt','w').write('%.6f'%(t0/1e9))
open(o+'/res.txt','w').write('%d %.3f %.3f %d'%(r,(w-t0)/1e9,u.ru_utime+u.ru_stime,u.ru_maxrss//1024))
