# looks for private things in projects, databases, settings and logs
import zipfile,re,sys,glob,collections,gzip
R=re.compile(rb"192\.168\.\d+\.\d+|/home/[A-Za-z0-9_.-]+|/var/home/[A-Za-z0-9_.-]+|[A-Za-z0-9_.+-]+@[A-Za-z0-9-]+\.[a-z]{2,}|trollo[a-z]*|(?:print_host|printhost_apikey|access_code|dev_id|serial_number|printer_agent)\"?\s*[:=]\s*\"?[^\",\n<]{1,60}|C:\\\\+Users\\\\+[^\\\\\"]+|<metadata name=\"(?:Designer|DesignerUserId|Author|Copyright|License|Origin|DesignModelId|DesignProfileId|ProfileUserName|ProfileUserId)\">[^<]{1,80}",re.I)
H=collections.defaultdict(collections.Counter); ex={}
def scan(tag,b,f):
    for m in R.findall(b): k=m[:90]; H[tag][k]+=1; ex.setdefault((tag,k),f)
for d in sys.argv[1:]:
    for f in glob.glob(d):
        try:
            if zipfile.is_zipfile(f):
                z=zipfile.ZipFile(f)
                for n in z.namelist():
                    scan(d,n.encode(),f)
                    if n.lower().endswith((".config",".rels",".xml",".json",".txt",".xmp",".xml_rels")) : scan(d,z.read(n),f)
                    elif n.endswith(".model"): b=z.read(n); scan(d,b[:20000]+b[-20000:],f)
            else: scan(d,open(f,"rb").read(60000000),f)
        except Exception as e: print("?",f,e)
for d,c in H.items():
    print("==",d)
    for k,n in c.most_common(25): print("  ",n,k.decode("latin1"),"|",ex[(d,k)].split("/")[-1])
