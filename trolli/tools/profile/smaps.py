# smaps.py <file>...: memory by kind, MB
import sys,re,collections,json
def cat(p,perm):
    b=p.split('/')[-1]
    if p.startswith('[heap]'): return 'heap'
    if p.startswith('[stack'): return 'stack'
    if p=='' or p.startswith('[anon'): return 'anonymous (heap areas of threads, TBB pool, thread stacks)'
    if 'snapmaker-orca' in b: return 'program file snapmaker-orca'
    if '/flame/out/' in p or b=='prof.so': return 'RECORDER'
    if re.search('LLVM|gallium|dri|libGL|EGL|swrast|drm|nvidia',p): return 'graphics driver files'
    if re.search('webkit|javascriptcore',b,re.I): return 'WebKit files'
    if '.so' in b: return 'other libraries'
    if 'font' in p or b.endswith(('.ttf','.otf','.ttc')): return 'fonts'
    if 'memfd' in p or 'SYSV' in p or '/dev/shm' in p: return 'shared picture buffers'
    return 'other files'
for f in sys.argv[1:]:
    c=collections.Counter(); r=collections.Counter(); k=None
    for l in open(f,errors='replace'):
        m=re.match(r'^[0-9a-f]+-[0-9a-f]+ (\S+) \S+ \S+ \S+\s*(.*)$',l)
        if m: k=cat(m.group(2).strip(),m.group(1)); continue
        if l.startswith('Pss:'): c[k]+=int(l.split()[1])/1024
        elif l.startswith('Rss:'): r[k]+=int(l.split()[1])/1024
    print(f, 'RSS %.0f PSS %.0f'%(sum(r.values())-r['RECORDER'],sum(c.values())-c['RECORDER'])); print('   ',json.dumps({a:round(b,1) for a,b in r.most_common() if b>=.5}))
