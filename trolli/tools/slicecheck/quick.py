import sys,math; from stops import lines
from multiprocessing import Pool
def f(fn):
    L=lines(fn); r=[]
    for name,g in (('left cubes',lambda c:c['start'][0]<125),('others',lambda c:c['start'][0]>=125)):
        o=[c for c in L if c['outer']>0 and g(c)]; op=[c for c in o if math.dist(c['start'],c['stop'])>.5 or c['len']<3 or c['a']!='Outer wall']
        s=sum((c['a']!='Inner wall')+(c['b']!='Inner wall') for c in op); T=sorted(c['len'] for c in o)
        r.append(f"{fn.split('/')[-2]:14s} {name:10s}: lines with outer wall {len(o)}, stops on the visible wall {s}, on the inner wall {2*len(op)-s}, median length {T[len(T)//2]:.1f}, under 5 mm {sum(t<5 for t in T)}")
    return '\n'.join(r)
if __name__=='__main__':
    with Pool(8) as P: print('\n'.join(P.map(f,sys.argv[1:])))
