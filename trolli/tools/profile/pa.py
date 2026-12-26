# pa.py make: projects with adaptive pressure advance and comments; pa.py check <plate.gcode>: has the printer the value of every "New PA"?
import sys,re,zipfile,json
if sys.argv[1]=="make":
    P="slicetest/proj/"; m=json.loads(zipfile.ZipFile(P+"x-pa.3mf").read("Metadata/project_settings.config"))["adaptive_pressure_advance_model"][0]
    for src,out in (("x-pa","pa-x"),("mybenchies","pa-myb"),("vy-benchy","pa-vy"),("fin-a-zbyobj3","pa-byobj"),("speed-byobj2","pa-byobj2"),("notower","pa-notower")):
        zi=zipfile.ZipFile(P+src+".3mf"); zo=zipfile.ZipFile(P+out+".3mf","w",zipfile.ZIP_DEFLATED)
        for i in zi.infolist():
            d=zi.read(i)
            if i.filename=="Metadata/project_settings.config":
                c=json.loads(d); n=max(1,len(c["filament_colour"]))
                c["gcode_comments"]="1"; c["adaptive_pressure_advance"]=["1"]*n; c["adaptive_pressure_advance_model"]=[m]*n
                c["adaptive_pressure_advance_bridges"]=["0"]*n; c["adaptive_pressure_advance_overhangs"]=["0"]*n
                c["enable_pressure_advance"]=["1"]*len(c["enable_pressure_advance"])
                d=json.dumps(c,indent=4).encode()
            zo.writestr(i,d)
        zo.close()
else:
    have=want=None; bad=n=lines=0; w=re.compile(r"New PA: ([-0-9.]+)"); s=re.compile(r"^(?:SET_PRESSURE_ADVANCE ADVANCE=|M900 K|M572 D0 S)([0-9.]+)")
    for l in open(sys.argv[2],errors="replace"):
        x=s.match(l)
        if x: have=float(x[1]); lines+=1; continue
        x=w.search(l)
        if x: want=float(x[1]); n+=1; continue
        if want is not None and l.startswith("G1 ") and " E" in l and "X" in l and " E-" not in l:
            if have is None or abs(have-want)>1.6e-4: bad+=1
            want=None
    print(sys.argv[2].split("/")[-2],"values",n,"lines",lines,"wrong in the printer",bad)
