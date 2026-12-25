#!/usr/bin/env python3
"""body.py CORE file.gcode [--png DIR] [--jobs N] [--list N]: is the body in filament CORE (1 based) closed, and hidden behind color?

Draws every layer (10 px per mm) and looks for sparse infill that nothing covers, at the sides, over and under it. Holes of the object
count as outside. Needs Pillow, runs on the PC. Printed arcs are refused: slice with enable_arc_fitting = 0.
  python3 body.py 2 h-3wall.gcode --within only_modifier:68,100,81,140 --layers 5
  python3 body.py 4 k-x-lying.gcode --layers 3
Limits: no color may use the filament of the body, and a gap narrower than 0.5 mm is not reported.
Exit code 0: closed, 1: leaks above --limit mm2 (default 1), 2: no body found.
"""
import sys, re, os, argparse, time
from multiprocessing import Pool
from PIL import Image, ImageDraw, ImageChops, ImageFilter

P = 10  # px per mm
SKIP = {'Prime tower', 'Custom', 'Support', 'Support interface', 'Support transition', 'Skirt', 'Brim'}
AND, OR, NOT = ImageChops.darker, ImageChops.lighter, ImageChops.invert
FREE = re.compile(b'\x00+')
num = re.compile(r'([XYE])(-?\d*\.?\d+)')

def parse(path, core):
    objs, tool, x, y, z, typ, name, width = {}, 0, 0., 0., 0., '', None, .45
    with open(path, errors='replace') as f:
        for l in f:
            c = l[0]
            if c == 'G':
                if l[1:3] in ('1 ', '0 '):
                    d = dict(num.findall(l))
                    nx = float(d['X']) if 'X' in d else x; ny = float(d['Y']) if 'Y' in d else y
                    if name and typ not in SKIP and 'E' in d and float(d['E']) > 0 and (nx, ny) != (x, y):
                        k = 'S' if typ == 'Sparse infill' else 'F' if tool == core else 'C'
                        objs.setdefault(name, {}).setdefault(z, []).append((k, x, y, nx, ny, width))
                    x, y = nx, ny
                elif l[1:3] in ('2 ', '3 ') and name and ' E' in l and typ not in SKIP:
                    sys.exit('printed arcs: slice with enable_arc_fitting = 0')
            elif c == ';':
                if l.startswith(';Z:'): z = float(l[3:])
                elif l.startswith(';TYPE:'): typ = l[6:].strip()
                elif l.startswith(';WIDTH:'): width = float(l[7:])
            elif c == 'T' and l[1:].strip().isdigit(): tool = int(l[1:])
            elif c == 'E':
                if l.startswith('EXCLUDE_OBJECT_START'): name = l.split('NAME=')[1].strip()
                elif l.startswith('EXCLUDE_OBJECT_END'): name = None
    return objs

def area(m): return m.histogram()[255] / P / P
def grow(m, r): return m.filter(ImageFilter.BoxBlur(r)).point(lambda v: 255 if v else 0) if r else m       # exact up to r = 7
def shrink(m, r): return m.filter(ImageFilter.BoxBlur(r)).point(lambda v: 255 if v == 255 else 0) if r else m
def opened(m, r=2): return grow(shrink(m, r), r)

def outside(b, inner=None):
    """What is reached from the corner without crossing the white pixels of b (4 neighbours).
    With inner: holes of the object too. A hole is a free patch, somewhere wider than 0.7 mm, that touches no line of `inner` (sparse infill, body)."""
    W, H = b.size; raw = b.tobytes(); parent = [0]; rows = []; prev = []
    def find(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]; i = parent[i]
        return i
    for r in range(H):
        cur = []; k = 0
        for m in FREE.finditer(raw, r * W, (r + 1) * W):
            a, e = m.start() - r * W, m.end() - r * W; label = -1
            while k < len(prev) and prev[k][1] <= a: k += 1
            q = k
            while q < len(prev) and prev[q][0] < e:
                root = find(prev[q][2])
                if label < 0: label = root
                elif root != label:
                    lo, hi = min(root, label), max(root, label); parent[hi] = lo; label = lo
                q += 1
            if label < 0:
                label = len(parent) if rows or cur else 0
                if label: parent.append(label)
            cur.append((a, e, label))
        rows.append(cur); prev = cur
    # the corner is free (1.5 mm of margin), its run has label 0
    out = bytearray(W * H); hole = {0}
    if inner is not None:
        touch = grow(inner, 1).tobytes(); wide = shrink(NOT(b), 3).tobytes(); good = set(); bad = set()
        for r, cur in enumerate(rows):
            for a, e, label in cur:
                root = find(label)
                if root not in good and wide.find(b'\xff', r * W + a, r * W + e) >= 0: good.add(root)
                if root not in bad and touch.find(b'\xff', r * W + a, r * W + e) >= 0: bad.add(root)
        hole |= good - bad
    for r, cur in enumerate(rows):
        for a, e, label in cur:
            if find(label) in hole: out[r * W + a:r * W + e] = b'\xff' * (e - a)
    return Image.frombytes('L', (W, H), bytes(out))

def draw(job):
    segs, W, H, x0, y0 = job
    m = {c: Image.new('L', (W, H), 0) for c in 'FCS'}; dr = {c: ImageDraw.Draw(m[c]) for c in m}
    for c, a, b, c2, d2, w in segs:
        r = w * P / 2; ax, ay, bx, by = (a - x0) * P, (b - y0) * P, (c2 - x0) * P, (d2 - y0) * P
        dr[c].line([ax, ay, bx, by], fill=255, width=max(1, round(w * P)))
        dr[c].ellipse([ax - r, ay - r, ax + r, ay + r], fill=255); dr[c].ellipse([bx - r, by - r, bx + r, by + r], fill=255)
    m['O'] = NOT(outside(OR(OR(m['F'], m['C']), m['S']), OR(m['F'], m['S'])))
    m['B'] = AND(NOT(outside(m['F'])), m['O'])  # the body and what it encloses
    return m

def where(m, x0, y0):
    b = m.getbbox()
    return b and '%.1f..%.1f, %.1f..%.1f' % (x0 + b[0] / P, x0 + b[2] / P, y0 + b[1] / P, y0 + b[3] / P)

def side(job):
    m, z, x0, y0, within = job
    if area(m['F']) < 1: return None
    r = AND(NOT(m['B']), m['S'])
    if within:
        part = Image.new('L', r.size, 0)
        ImageDraw.Draw(part).rectangle([(within[0] - x0) * P, (within[1] - y0) * P, (within[2] - x0) * P, (within[3] - y0) * P], fill=255); r = AND(r, part)
    r = opened(r); f1 = shrink(m['F'], 1); o = NOT(m['O']); near = None
    for k in range(1, 16):
        o = grow(o, 1)
        if area(AND(o, f1)) > .05: near = (k / P, z, where(AND(o, f1), x0, y0)); break
    return area(r), near, where(r, x0, y0)

def updown(job):
    a, b, za, zb, x0, y0 = job; out = []
    for lo, hi, w, z in ((a, b, 'top', za), (b, a, 'bottom', zb)):
        hollow = AND(lo['O'], NOT(OR(lo['F'], lo['C'])))  # sparse infill and the air in it
        r = opened(AND(AND(hollow, lo['B']), opened(hi['C'])), 3)
        out.append((area(r), w, z, where(r, x0, y0)))
    return out

def count_layers(M, zs, step, x0, y0, wanted):
    """Fewest layers of the object over (step 1) or under (-1) the body, and every place with fewer than wanted."""
    best = None; thin = []; n = Image.new('L', M[0]['F'].size, 0); one = Image.new('L', n.size, 1); w = 'over' if step > 0 else 'under'
    for i in (range(len(M) - 1, -1, -1) if step > 0 else range(len(M))):
        if area(M[i]['F']) >= 1:
            f1 = shrink(M[i]['F'], 1); few = lambda v: opened(AND(f1, n.point(lambda p: 255 if p <= v else 0)))
            for v in range(0, 40 if best is None else best[0]):
                if area(hit := few(v)) > .05: best = (v, zs[i], round(area(hit), 1), where(hit, x0, y0)); break
            if wanted and area(hit := few(wanted - 1)) > .05: thin.append((area(hit), w, zs[i], where(hit, x0, y0)))
        n = AND(ImageChops.add(n, one), M[i]['O'])
    return best, thin

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('core', type=int); ap.add_argument('file'); ap.add_argument('--png'); ap.add_argument('--object')
    ap.add_argument('--within', action='append', default=[], help='NAME:x0,y0,x1,y1 only this part of the object has a body (a modifier); infill elsewhere is no leak')
    ap.add_argument('--layers', type=int, default=0, help='list places of the body with fewer layers of the object over or under them')
    ap.add_argument('--jobs', type=int, default=min(8, os.cpu_count() or 1)); ap.add_argument('--list', type=int, default=5); ap.add_argument('--limit', type=float, default=1.)
    a = ap.parse_args(); t = time.time(); objs = parse(a.file, a.core - 1); bad = found = 0
    with Pool(a.jobs) as pool:
        for n, layers in objs.items():
            if a.object and a.object not in n: continue
            zs = sorted(layers); al = [p for q in layers.values() for p in q]
            x0 = min(min(p[1], p[3]) for p in al) - 1.5; y0 = min(min(p[2], p[4]) for p in al) - 1.5
            W = int((max(max(p[1], p[3]) for p in al) + 1.5 - x0) * P) + 1; H = int((max(max(p[2], p[4]) for p in al) + 1.5 - y0) * P) + 1
            M = pool.map(draw, [(layers[z], W, H, x0, y0) for z in zs], chunksize=4)
            within = next(([float(v) for v in w.split(':')[1].split(',')] for w in a.within if w.split(':')[0] in n), None)
            s = pool.map(side, [(m, z, x0, y0, within) for m, z in zip(M, zs)], chunksize=4)
            u = pool.map(updown, [(M[i], M[i + 1], zs[i], zs[i + 1], x0, y0) for i in range(len(M) - 1)], chunksize=4)
            body = [v for v in s if v]; found += len(body)
            total = {'side': sum(v[0] for v in body), 'top': sum(v[0][0] for v in u), 'bottom': sum(v[1][0] for v in u)}
            worst = [(v[0], 'side', z, v[2]) for v, z in zip(s, zs) if v and v[0] > .5] + [q for v in u for q in v if q[0] > .5]
            near = [v[1] for v in body if v[1]]; bad += sum(total.values()) > a.limit
            (over, t1), (under, t2) = (count_layers(M, zs, d, x0, y0, a.layers) for d in (1, -1)) if body else ((None, []), (None, []))
            print(f"{n}: body in {len(body)} of {len(M)} layers; closest to the outside {min(near) if near else '-'} mm; "
                  f"layers over it {over}, under it {under}; leaks mm2: " + ' '.join(f'{k} {v:.1f}' for k, v in total.items()))
            for v in sorted(worst, reverse=True)[:a.list]: print(f"   {v[0]:7.1f} mm2 {v[1]:6} z {v[2]:.2f}  at {v[3]}")
            if a.layers:
                print(f'   body with fewer than {a.layers} layers: over it {sum(v[0] for v in t1):.1f} mm2, under it {sum(v[0] for v in t2):.1f} mm2')
                for v in sorted(t1 + t2, reverse=True)[:a.list]: print(f"   {v[0]:7.2f} mm2 {v[1]:6} z {v[2]:.2f}  at {v[3]}")
            if a.png:
                os.makedirs(a.png, exist_ok=True)
                for z in sorted({v[2] for v in sorted(worst, reverse=True)[:a.list]}):
                    for i in range(max(0, zs.index(z) - 1), min(len(M), zs.index(z) + 2)):
                        m = M[i]; Image.merge('RGB', (m['C'], m['F'], m['S'])).resize((W * 2, H * 2)).save(f"{a.png}/{re.sub('[^A-Za-z0-9]+', '_', n)[:30]}-z{zs[i]:.2f}.png")
    print(f'{time.time() - t:.1f} s'); sys.exit(2 if not found else 1 if bad else 0)

if __name__ == '__main__': main()
