import re,math,sys
for p in sys.argv[1:]:
    x=y=0; after=False; tot=0;n=0;long=0;d=0;s=None
    for l in open(p):
        if re.match(r"T[0-3]\b",l): after=True; d=0; s=(x,y); continue
        if re.match(r"G[0-3] ",l):
            a=dict((k,float(v)) for k,v in re.findall(r"([XYEZ])(-?[\d.]+)",l.split(";")[0])); nx,ny=a.get("X",x),a.get("Y",y)
            if after:
                d+=math.hypot(nx-x,ny-y)
                if a.get("E",0)>0 and (nx,ny)!=(x,y):
                    n+=1; tot+=d-math.hypot(nx-s[0],ny-s[1]); long+=d-math.hypot(nx-s[0],ny-s[1])>40; after=False
            x,y=nx,ny
    print(p,n,"changes, extra way",round(tot),"mm, over 40 mm:",long)
