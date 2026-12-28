# tool changes, time, plastic (model and tower) of G-code files; changes per layer
import re,sys,collections
for f in sys.argv[1:]:
    tool=None; n=0; typ=''; mm=collections.Counter(); meta={}; per=collections.Counter(); lay=0; types=collections.Counter()
    for l in open(f,errors='replace'):
        if l.startswith(';TYPE:'): typ=l[6:].strip()
        elif l.startswith(';LAYER_CHANGE'): lay+=1
        elif l.startswith('; ') and ' = ' in l:
            for k in ('total filament used [g]','total filament change','estimated printing time (normal mode)','gradient_fewer_tool_changes'):
                if l.startswith('; '+k): meta[k]=l.split(' = ')[1].strip()
        m=re.match(r'T(\d)\b',l)
        if m and m[1]!=tool: tool=m[1]; n+=1; per[lay]+=1
        if l.startswith('G1 '):
            a=re.search(r' E(-?[\d.]+)',l)
            if a and re.search(r' [XY]',l) and float(a[1])>0: mm['tower' if typ=='Prime tower' else 'model']+=float(a[1]); types[typ]+=float(a[1])
    d=collections.Counter(per.values())
    print(f.split('/')[-2] if '/' in f else f, 'changes',n, meta.get('estimated printing time (normal mode)'), meta.get('total filament used [g]'),'g', 'model %.1f mm tower %.1f mm'%(mm['model'],mm['tower']), 'changes per layer',dict(sorted(d.items())), 'option',meta.get('gradient_fewer_tool_changes'))
