# finds painted projects; or compares two exported projects
import zipfile,sys,glob,re,collections
A=[b'paint_supports',b'paint_seam',b'paint_color',b'paint_fuzzy',b'face_property']
if sys.argv[1]=='find':
    got=collections.defaultdict(list)
    for f in sorted(glob.glob('slicetest/proj/*.3mf')):
        z=zipfile.ZipFile(f)
        for n in z.namelist():
            if n.endswith('.model'):
                d=z.read(n)
                for a in A:
                    c=d.count(a+b'=')+d.count(a+b'_skin=')
                    if c: got[a].append((f[15:-4],c))
    for a in A: print(a.decode(),len(got[a]),got[a][:4])
else:
    x,y=[zipfile.ZipFile(p) for p in sys.argv[2:4]]
    c=lambda b: re.sub(rb'(UUID="[^"]*"|<metadata name="(CreationDate|ModificationDate)">[^<]*)',b'',b)
    bad=[n for n in sorted(set(x.namelist())|set(y.namelist())) if n not in x.namelist() or n not in y.namelist() or c(x.read(n))!=c(y.read(n))]
    print('same' if not bad else 'DIFF',len(x.namelist()),bad)
