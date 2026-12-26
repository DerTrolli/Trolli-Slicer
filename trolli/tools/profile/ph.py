import json,glob,sys
r=json.load(open(glob.glob(sys.argv[1])[0])); mn=float(sys.argv[2])
def p(t,d,m,tot,dep):
    if t[1]<m or d>dep: return
    print(" "*d,round(t[1]),t[0][:95])
    ch=t[2] if len(t)>2 else []
    for c in ch: p(c,d+1,m,tot,dep)
for h in r.get('phases',[]):
    print('=====',h['name'],'dur %.1f cpu %.0f ms heap %.0f rss %s'%(h['dur'],h['cpu_ms'],h.get('heap_mb',0),h['rss_end']),h['threads'][:7])
    if len(sys.argv)>3 and h['name'] in sys.argv[3].split(','):
        k=sys.argv[4]; t=h[k]; p(t,0,t[1]*mn/100,t[1],int(sys.argv[5]))
