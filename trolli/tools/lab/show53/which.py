import re,subprocess,os,sys
src=open("show53/versions_run.py").read(); g={}; sys.argv=["x","/dev/null"]
exec(compile(src[:src.index("D={p[0]")],"v","exec"),g)
g["RUN"]=g["RUN"].replace("print(","subprocess.run(\"md5sum /app/bin/snapmaker-orca; grep -m1 -i generated /tmp/o/*.gcode; grep -v ^\\\\; /tmp/o/plate_1.gcode | md5sum\",shell=True); print(",1)
o=subprocess.run
def show(*a,**k):
    r=o(*a,**k); print(r.stdout[:600],r.stderr[-300:]); return r
g["subprocess"]=type("S",(),{"run":staticmethod(show)})
for v in ("original","0.5.0"): print(v,g["one"](v,"g-3-1-standard"))
