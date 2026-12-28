import sys,hashlib
h={};z=0;key="start"
for l in open(sys.argv[1],errors="replace"):
    if l.startswith("; FEATURE:") or l.startswith(";TYPE:"): key=l.split(":",1)[1].strip().replace(" ","_")
    elif l.startswith(";Z:") or l.startswith("; Z_HEIGHT:"): z=float(l.split(":")[1])
    elif l.startswith("G1") and " E" in l and " E-" not in l and "upport" not in key and key!="Skirt": h.setdefault((z,key),hashlib.md5()).update(l.encode())
for (z,k),x in h.items(): print("PROBE GC",round(z*1000),x.hexdigest()[:8],k,0,0)
