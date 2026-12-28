import zipfile,hashlib,glob,sys,collections
def go(d):
    S={}; tot=0; n=0; ext=collections.Counter()
    for f in sorted(glob.glob(d+"/*.3mf")):
        z=zipfile.ZipFile(f); n+=1
        for i in z.infolist():
            tot+=i.compress_size
            k=(i.CRC,i.file_size)
            if k not in S: S[k]=i.compress_size; ext[i.filename.split("/")[-1].split(".")[-1] if "Objects" not in i.filename else "mesh"]+=i.compress_size
    return d,n,tot//10**6,sum(S.values())//10**6,{k:round(v/1e6,1) for k,v in ext.most_common(6)}
from multiprocessing import Pool
with Pool(4) as p:
    for r in p.imap(go,["show/grid","show/proj","bench/proj","slicetest/proj"]): print(r)
