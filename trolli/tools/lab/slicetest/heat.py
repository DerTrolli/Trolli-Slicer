# heat.py file: nozzle temperatures at tool changes, standby waits, fan and acceleration limits
import re,sys
for f in sys.argv[1:]:
    tool=None;tgt={};n=0;cold=0;coldest=999;wait=0;last=None;pre=0;printed=set();acc=0;zmax=0;res={}
    pending=None;layer=0;moves=0;spd=0;f_=0
    for l in open(f):
        if l.startswith("; EXECUTABLE_BLOCK_END"): break
        if l.startswith(";LAYER_CHANGE"): layer+=1
        m=re.match(r"M10([49])\b(.*)",l)
        if m:
            a=dict(re.findall(r"([STA])(-?[\d.]+)",m[2].split(";")[0])); t=int(float(a.get("T",tool or 0))); tgt[t]=float(a.get("S",0))
            if m[1]=="9": wait+=1; res[t]="hot"
            continue
        m=re.match(r"T(\d)\b",l)
        if m:
            if int(m[1])!=tool: n+=1; pending=True
            tool=int(m[1]); continue
        m=re.search(r"ACCEL=(\d+)",l)
        if m: acc=max(acc,int(m[1]))
        if l.startswith("G1 "):
            m=re.search(r" F([\d.]+)",l)
            if m: f_=float(m[1]); spd=max(spd,f_)
            m=re.search(r" E(-?[\d.]+)",l)
            if m and float(m[1])>0 and pending and layer:
                pending=False; t=tgt.get(tool,0)
                if t<200: cold+=1; coldest=min(coldest,t)
    print(f,"changes",n,"waits for heat",wait,"starts below 200 C:",cold,coldest if cold else "","| top acceleration",acc,"top speed mm/s",spd/60)
