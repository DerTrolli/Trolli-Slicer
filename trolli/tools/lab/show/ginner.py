import subprocess,os,resource,time,sys,json,glob
o,cores,lim=sys.argv[1:4]; cmd=json.loads(sys.argv[4]); t0=time.time_ns()
with open(o+'/log.txt','wb') as f:
    p=subprocess.Popen(['taskset','-c',cores]+cmd,stdout=f,stderr=f)
    try: r=p.wait(float(lim))
    except subprocess.TimeoutExpired: p.kill(); p.wait(); r=-99
e=time.time_ns(); g=glob.glob(o+'/*.gcode'); w=os.stat(g[0]).st_mtime_ns if g else e; u=resource.getrusage(resource.RUSAGE_CHILDREN)
open(o+'/res.txt','w').write('%d %.3f %.3f %d'%(r,(w-t0)/1e9,u.ru_utime+u.ru_stime,u.ru_maxrss//1024))
