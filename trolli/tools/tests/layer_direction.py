#!/usr/bin/env python3
"""Test of the own directions and densities of the top and the bottom.

layer_direction.py make <proj folder> <models folder>   writes the test projects ld-*.3mf (needs ../bench/make.py and the projects it starts from)
layer_direction.py check <folder with ld-*/plate_1.gcode>   measures the real direction of the lines in the G-code and says OK or WRONG

Two flat boxes, 5.0 and 5.2 mm high, so that the tops lie on an odd and on an even layer: a set direction must be the same on both,
the usual direction turns by 90 degrees from layer to layer."""
import sys,os,re,math,collections,json
S={'solid_infill_direction':'45','infill_direction':'45','enable_prime_tower':'0'}
# name: (settings, turn of the model, expected direction of top / bottom / solid inside / ironing; None = not checked, 'alt' = alternates)
CASES={
 'default':({},0,'alt','alt45','alt',None),
 'minus1':({'top_layer_direction':'-1','bottom_layer_direction':'-1'},0,'alt','alt45','alt',None),
 'top0':({'top_layer_direction':'0'},0,0,'alt45','alt',None),
 'bottom90':({'bottom_layer_direction':'90'},0,'alt',90,'alt',None),
 'both':({'top_layer_direction':'20','bottom_layer_direction':'110'},0,20,110,'alt',None),
 'template':({'top_layer_direction':'20','bottom_layer_direction':'110','solid_infill_rotate_template':'70'},0,20,110,70,None),
 'model30':({'top_layer_direction':'20','bottom_layer_direction':'110','align_infill_direction_to_model':'1'},30,50,140,None,None),
 'ironing':({'top_layer_direction':'20','ironing_type':'top'},0,20,'alt45','alt',20),
 'ironing-own':({'top_layer_direction':'20','ironing_type':'top','ironing_angle':'70'},0,20,'alt45','alt','alt70'),
 'dense50':({'top_surface_density':'50%','bottom_surface_density':'50%'},0,'alt','alt45','alt',None),
}
def make(P,MD):
    src=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','bench','make.py')).read(); sys.argv=['make.py',P,MD]; g={}
    exec(compile(src[:src.index('ONLY=set(sys.argv[3]')],'make.py','exec'),g); g['ONLY']=None
    for h in ('5','5.2'): g['M']['box'+h]=g['box'](20,20,float(h))
    for n,(c,turn,*_) in CASES.items(): g['make']('ld-'+n,'direction',[g['ob']('box5',z=turn),g['ob']('box5.2',z=turn)],{**S,**c})
def measure(f):
    d=collections.defaultdict(lambda:collections.defaultdict(collections.Counter)); vol=collections.Counter(); x=y=0.; ty=''; ly=-1
    for l in open(f,errors='replace'):
        if l.startswith(';TYPE:'): ty=l[6:].strip()
        elif l.startswith(';LAYER_CHANGE'): ly+=1
        elif l[:3] in('G1 ','G0 '):
            v={k:float(q) for k,q in re.findall(r'([XYE])(-?\d*\.?\d+)',l.split(';')[0])}
            nx,ny=v.get('X',x),v.get('Y',y); L=math.hypot(nx-x,ny-y)
            if v.get('E',0)>0 and L>0:
                vol[ty]+=v['E']
                if L>4: d[ty][ly][round(math.degrees(math.atan2(ny-y,nx-x)))%180]+=L
            x,y=nx,ny
    return d,vol
def mains(layers): return {l:c.most_common(1)[0][0] for l,c in layers.items() if sum(c.values())>100}   # without the narrow rings behind the walls (72 mm per layer)
near=lambda a,b:min((a-b)%180,(b-a)%180)<=1
def verdict(want,m):
    if want is None: return None
    if not m: return False
    if isinstance(want,int): return all(near(a,want) for a in m.values())
    b=int(want[3:] or 45); return all(near(a,b) or near(a,b+90) for a in m.values()) and (len(m)<2 or len(set(m.values()))>1)
def check(D):
    bad=0; ref=None
    for n,(c,turn,*want) in CASES.items():
        f='%s/ld-%s/plate_1.gcode'%(D,n)
        if not os.path.exists(f): print(n,'NO FILE'); bad+=1; continue
        d,vol=measure(f); ref=ref or vol
        for t,w in zip(('Top surface','Bottom surface','Internal solid infill','Ironing'),want):
            m=mains(d[t]); ok=verdict(w,m)
            if ok is not None: bad+=not ok; print('%-12s %-22s want %-6s got %-24s %s'%(n,t,w,sorted(set(m.values())),'OK' if ok else 'WRONG'))
        if n=='dense50':
            for t in ('Top surface','Bottom surface'): r=vol[t]/ref[t]; ok=.4<r<.6; bad+=not ok; print('%-12s %-22s plastic %.0f %% of the usual %s'%(n,t,100*r,'OK' if ok else 'WRONG'))
    print('ALL OK' if not bad else '%d WRONG'%bad); return bad
if __name__=='__main__': sys.exit(make(*sys.argv[2:4]) if sys.argv[1]=='make' else check(sys.argv[2]))
