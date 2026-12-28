# makes copies of test projects with other settings: tops-mk.py <source> <name> key=value ...
import sys,zipfile,json
src,dst=sys.argv[1:3];kv=dict(a.split('=',1) for a in sys.argv[3:])
i=zipfile.ZipFile('proj/%s.3mf'%src);o=zipfile.ZipFile('proj/tops-%s.3mf'%dst,'w',zipfile.ZIP_DEFLATED)
for n in i.namelist():
    d=i.read(n)
    if n=='Metadata/project_settings.config':
        c=json.loads(d)
        for k,v in kv.items(): c[k]=v.split(';') if isinstance(c.get(k),list) else v
        s=c['different_settings_to_system'];s[0]=';'.join(sorted(set(filter(None,s[0].split(';')))|set(kv)));d=json.dumps(c,indent=1)
    o.writestr(n,d)
o.close()
