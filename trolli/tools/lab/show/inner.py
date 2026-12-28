import subprocess,os,resource,time,sys
o,t,c,lim=sys.argv[1:5]; t0=time.time_ns()
with open(o+'/log.txt','wb') as f:
    p=subprocess.Popen(['taskset','-c',c,'/app/bin/snapmaker-orca','--datadir','/tmp/d','--slice','0','--outputdir',o,'--debug','4',t],stdout=f,stderr=f)
    try: r=p.wait(float(lim))
    except subprocess.TimeoutExpired: p.kill(); p.wait(); r=-99
e=time.time_ns(); g=o+'/plate_1.gcode'; w=os.stat(g).st_mtime_ns if os.path.exists(g) else e; u=resource.getrusage(resource.RUSAGE_CHILDREN)
open(o+'/res.txt','w').write('%d %.3f %.3f %d'%(r,(w-t0)/1e9,u.ru_utime+u.ru_stime,u.ru_maxrss//1024))
