import sys,re,datetime
T=lambda l: datetime.datetime.strptime(l[1:27],"%Y-%m-%d %H:%M:%S.%f")
K=["set print's callback to default","Slicing process finished","Exporting G-code finished"]
for f in sys.argv[1:]:
    t={}; tw=[]
    for l in open(f,errors='replace'):
        if l[:2]!='[2': continue
        for k in K:
            if k in l: t[k]=T(l)
        if 'Wipe tower generation' in l or 'wipe tower dependency' in l: tw.append(T(l))
    print(f.split('/')[-2:], 'slicing %.1f s export %.1f s'%((t[K[1]]-t[K[0]]).total_seconds(),(t[K[2]]-t[K[1]]).total_seconds()), 'tower plan %.2f s'%((tw[-1]-tw[0]).total_seconds() if tw else 0))
