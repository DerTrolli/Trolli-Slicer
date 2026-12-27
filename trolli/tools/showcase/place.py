#!/usr/bin/env python3
# place.py <grid folder>: puts the 25 copies of the comparison plates (g-*-25-*.3mf) where the plain file for PrusaSlicer and Cura has them, five rows of five.
# The usual placing of make.py needs seven rows, and the last copy stands 1 mm over the edge of the bed. Only the positions change; the models are copied as they are packed.
import sys,os,re,glob,zipfile,copy,struct
G=sys.argv[1]; T=re.compile(r'(<item [^>]*transform=")([^"]*)(")')
for f in sorted(glob.glob(G+'/g-*-25-*.3mf')):
    lv=re.match(r'g-(\d+)-25-',os.path.basename(f))[1]; want=[t[1].split() for t in T.findall(zipfile.ZipFile('%s/g-%s-25.3mf'%(G,lv)).read('3D/3dmodel.model').decode())]
    assert len(want)==25; it=iter(want); tmp=f+'.new'
    with zipfile.ZipFile(f) as a, zipfile.ZipFile(tmp,'w') as b, open(f,'rb') as raw:
        for i in a.infolist():
            if i.filename=='3D/3dmodel.model':
                m,n=T.subn(lambda q:q[1]+' '.join(q[2].split()[:9]+next(it)[9:11]+q[2].split()[11:])+q[3],a.read(i).decode()); assert n==25; b.writestr(i.filename,m,zipfile.ZIP_DEFLATED); continue
            raw.seek(i.header_offset); h=raw.read(30); assert not i.flag_bits&8; size=30+sum(struct.unpack('<HH',h[26:30]))+i.compress_size
            c=copy.copy(i); c.header_offset=b.fp.tell(); raw.seek(i.header_offset); left=size
            while left: d=raw.read(min(left,1<<20)); b.fp.write(d); left-=len(d)
            b.filelist.append(c); b.NameToInfo[c.filename]=c; b.start_dir=b.fp.tell(); b._didModify=True
    os.replace(tmp,f); print(os.path.basename(f),'ok')
