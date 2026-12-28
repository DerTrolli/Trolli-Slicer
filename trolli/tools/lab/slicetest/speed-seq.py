# the tools of some layers and what each prints: object, line type, height of the nozzle
import re,sys
f=sys.argv[1]; want=set(map(int,sys.argv[2:])); tool=None; lay=0; typ=''; name=''; z=0; cur=None; out=[]
for l in open(f,errors='replace'):
    if l.startswith(';LAYER_CHANGE'): lay+=1; out.append((lay,'---- layer %d'%lay)); cur=None
    elif l.startswith(';TYPE:'): typ=l[6:].strip()
    elif l.startswith('EXCLUDE_OBJECT_START'): name=l.split('NAME=')[1].strip()
    m=re.match(r'T(\d)\b',l)
    if m: tool=m[1]
    if l.startswith('G1 '):
        a=dict(re.findall(r' ([XYZE])(-?[\d.]+)',l.split(';')[0]))
        if 'Z' in a: z=float(a['Z'])
        if 'E' in a and float(a['E'])>0 and ('X' in a or 'Y' in a) and typ!='Prime tower':
            k=(lay,tool,name,'wall' if 'wall' in typ else 'other')
            if cur is None or cur[0]!=k: cur=[k,z,z]; out.append((lay,cur))
            cur[1]=min(cur[1],z); cur[2]=max(cur[2],z)
for lay,o in out:
    if lay in want: print(o if isinstance(o,str) else 'T%s %-34s %-6s z %.3f..%.3f'%(o[0][1],o[0][2],o[0][3],o[1],o[2]))
