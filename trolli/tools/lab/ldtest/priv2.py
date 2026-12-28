import gzip,glob,re,collections,sys
R=re.compile(rb"192\.168\.\d+\.\d+|/(?:var/)?home/[A-Za-z0-9_.-]+|[A-Za-z0-9_.+-]+@[A-Za-z0-9-]+\.[a-z]{2,}|hostname[^\n]{0,60}|serial[^\n]{0,60}",re.I)
c=collections.Counter(); ex={}
for f in glob.glob("show/logs/*/*.gz")[::7]+glob.glob("show53/logs/*/*.gz")[::5]+[q for q in glob.glob("show/peek/**/*",recursive=True) if q.endswith((".gz",".txt",".log",".json",".csv",".tsv"))][::3]:
    b=(gzip.open(f) if f.endswith(".gz") else open(f,"rb")).read()
    for m in R.findall(b): c[m[:80]]+=1; ex.setdefault(m[:80],f)
for k,n in c.most_common(20): print(n,k,ex[k])
print("done")
