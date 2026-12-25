#!/usr/bin/env python3
"""Smoother slopes: make test projects and check that the nozzle follows the model.

zshift.py make <template.3mf> <folder> [prefix]   writes <prefix>-*.3mf, small meshes with known surfaces
zshift.py check <file.gcode> [min_z] [angle]      compares nozzle height and plastic with these surfaces (exit code 1 = a check failed)
"""
import json, math, re, sys, zipfile

T10, T30 = math.tan(math.radians(10)), math.tan(math.radians(30))
R = 20.0            # dome

def box(x0, y0, z0, x1, y1, z1, top=None, bottom=None):
    """top(x, y), bottom(x, y): height of the four upper or lower corners"""
    v = [(x, y, bottom(x, y) if bottom else z0) for y in (y0, y1) for x in (x0, x1)] + [(x, y, top(x, y) if top else z1) for y in (y0, y1) for x in (x0, x1)]
    return v, [(0,2,3),(0,3,1),(4,5,7),(4,7,6),(0,1,5),(0,5,4),(2,6,7),(2,7,3),(0,4,6),(0,6,2),(1,3,7),(1,7,5)]

def dome(n=180, rings=60):
    v, f = [(0.0, 0.0, 0.0)], []
    for i in range(rings):
        a = math.pi / 2 * i / rings
        v += [(R * math.cos(a) * math.cos(2 * math.pi * k / n), R * math.cos(a) * math.sin(2 * math.pi * k / n), R * math.sin(a)) for k in range(n)]
    v.append((0.0, 0.0, R))
    at = lambda i, k: 1 + i * n + k % n
    for k in range(n):
        f.append((0, at(0, k + 1), at(0, k)))
        for i in range(rings - 1):
            f += [(at(i, k), at(i, k + 1), at(i + 1, k + 1)), (at(i, k), at(i + 1, k + 1), at(i + 1, k))]
        f.append((at(rings - 1, k), at(rings - 1, k + 1), len(v) - 1))
    return v, f

wedge10 = lambda x, y: 2 + (x + 20) * T10
wedge30 = lambda x, y: 2 + (x + 10) * T30
roof    = lambda x, y: 5 + (x + 10) * T10
ramp    = lambda x, y: 6 + (x + 7) * T10

def dome_top(x, y):
    r2 = x * x + y * y
    return math.sqrt(R * R - r2) if r2 < R * R else None
def inside(hx, hy, fn):
    return lambda x, y: fn(x, y) if abs(x) < hx and abs(y) < hy else None
def pocket_top(x, y):
    return 7.1 if abs(x) < 5 and abs(y) < 5 else 10.0

def ramp_top(x, y):
    return ramp(x, y) if abs(x) < 7 and abs(y) < 7 else 10.0

# name, position, turned by (degrees), parts (mesh, type), surface in object coordinates
OBJECTS = [
    ("dome",      60,  60,  0, [(dome(), "normal_part")], dome_top),
    ("wedge10",  115,  50,  0, [(box(-20, -10, 0, 20, 10, 0, wedge10), "normal_part")], inside(20, 10, wedge10)),
    ("turned",   115,  90, 37, [(box(-20, -10, 0, 20, 10, 0, wedge10), "normal_part")], inside(20, 10, wedge10)),
    ("wedge30",   60, 100,  0, [(box(-10, -10, 0, 10, 10, 0, wedge30), "normal_part")], inside(10, 10, wedge30)),
    ("box10.1",   60, 130,  0, [(box(-8, -8, 0, 8, 8, 10.1), "normal_part")], inside(8, 8, lambda x, y: 10.1)),
    ("pocket",    90, 130,  0, [(box(-10, -10, 0, 10, 10, 10), "normal_part"), (box(-5, -5, 7.1, 5, 5, 12), "negative_part")], inside(10, 10, pocket_top)),
    ("two parts", 120, 130, 0, [(box(-10, -10, 0, 10, 10, 6), "normal_part"), (box(-10, -6, 3, 10, 6, 0, roof), "normal_part")],
     inside(10, 10, lambda x, y: max(6, roof(x, y)) if abs(y) < 6 else 6)),
    ("ramp pocket", 150, 130, 0, [(box(-10, -10, 0, 10, 10, 10), "normal_part"), (box(-7, -7, 0, 7, 7, 12, None, ramp), "negative_part")], inside(10, 10, ramp_top)),
]

def make(template, folder, prefix):
    src = zipfile.ZipFile(template)
    base = json.loads(src.read("Metadata/project_settings.config"))
    head = re.match(r".*?<resources>", src.read("3D/3dmodel.model").decode(), re.S).group(0)
    for name, objects, parts in OBJECT_FILES:
        for variant, extra in VARIANTS.items():
            if parts and variant not in parts:
                continue
            c = dict(base)
            c.update({"mixed_filament_definitions": "", "wall_filament": "1", "sparse_infill_filament": "1", "solid_infill_filament": "1", "enable_support": "0",
                      "raft_layers": "0", "enable_prime_tower": "0", "seam_slope_type": "none", "zaa_enabled": "1", "zaa_min_z": "0.05",
                      "zaa_minimize_perimeter_height": "0", "brick_layers": "0", "color_core": "0"})
            c.update(extra)
            c["different_settings_to_system"][0] = ";".join(sorted(set(filter(None, c["different_settings_to_system"][0].split(";"))) | set(extra) | {"zaa_enabled"}))
            res = items = ms = ""
            n = 0
            for oname, x, y, turn, meshes, _ in objects:
                comps = pt = ""
                for (v, f), kind in meshes:
                    n += 1
                    res += f'<object id="{n}" type="model"><mesh><vertices>' + "".join('<vertex x="%.6f" y="%.6f" z="%.6f"/>' % p for p in v) + "</vertices><triangles>"
                    res += "".join('<triangle v1="%d" v2="%d" v3="%d"/>' % t for t in f) + "</triangles></mesh></object>\n"
                    comps += f'<component objectid="{n}" transform="1 0 0 0 1 0 0 0 1 0 0 0"/>'
                    pt += f'<part id="{n}" subtype="{kind}"><metadata key="name" value="{kind}"/><metadata key="matrix" value="1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1"/></part>\n'
                n += 1
                res += f'<object id="{n}" type="model"><components>{comps}</components></object>\n'
                co, si = math.cos(math.radians(turn)), math.sin(math.radians(turn))
                items += f'<item objectid="{n}" transform="{co} {si} 0 {-si} {co} 0 0 0 1 {x} {y} 0" printable="1"/>\n'
                ms += f'<object id="{n}"><metadata key="name" value="{oname}"/><metadata key="extruder" value="1"/>{pt}</object>\n'
            o = zipfile.ZipFile(f"{folder}/{prefix}{name}-{variant}.3mf", "w", zipfile.ZIP_DEFLATED)
            o.writestr("[Content_Types].xml", src.read("[Content_Types].xml"))
            o.writestr("_rels/.rels", '<?xml version="1.0" encoding="UTF-8"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Target="/3D/3dmodel.model" Id="rel-1" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/></Relationships>')
            o.writestr("3D/3dmodel.model", head + "\n" + res + "</resources>\n<build>\n" + items + "</build>\n</model>\n")
            o.writestr("Metadata/project_settings.config", json.dumps(c, indent=1))
            o.writestr("Metadata/model_settings.config", '<?xml version="1.0" encoding="UTF-8"?>\n<config>\n' + ms + "</config>\n")
            o.close()

VARIANTS = {
    "off":     {"zaa_enabled": "0"},
    "classic": {"wall_generator": "classic"},
    "arachne": {"wall_generator": "arachne"},
    "raft":    {"wall_generator": "classic", "raft_layers": "3"},
    "raftara": {"wall_generator": "arachne", "raft_layers": "3"},
    "iron":    {"wall_generator": "classic", "ironing_type": "top"},
    "scarf":   {"wall_generator": "classic", "seam_slope_type": "all", "seam_slope_conditional": "0"},
    "arcs":    {"wall_generator": "arachne", "enable_arc_fitting": "1", "ironing_type": "top"},
    "body":    {"wall_generator": "classic", "color_core": "1", "color_core_filament": "2", "enable_prime_tower": "1"},
    "outer":   {"wall_generator": "classic", "wall_sequence": "outer wall/inner wall"},
    "lower":   {"wall_generator": "classic", "zaa_minimize_perimeter_height": "35"},
    "fuzzy":   {"wall_generator": "classic", "fuzzy_skin": "all"},
}
OBJECT_FILES = [("shapes", OBJECTS, None)]

def surface(x, y):
    """(object, height, slope) under a point of the plate"""
    for name, ox, oy, turn, _, fn in OBJECTS:
        co, si = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        px, py = co * (x - ox) + si * (y - oy), -si * (x - ox) + co * (y - oy)
        h = fn(px, py)
        if h is None:
            if math.hypot(px, py) < 24 and (fn(px * .5, py * .5) is not None):
                return name, None, 0
            continue
        e = 0.01
        a, b = fn(px + e, py), fn(px, py + e)
        slope = math.degrees(math.atan(math.hypot(a - h, b - h) / e)) if a is not None and b is not None else 0
        return name, h, slope
    return None, None, 0

def check(path, min_z=0.05, angle=0.0):
    text = open(path, errors="replace").read().split("\n")
    layers, x, y, z, kind = [], None, None, 0.0, ""
    lines = []                                   # layer, type, a, b, e
    pos = {"X": 0.0, "Y": 0.0, "Z": 0.0}
    for t in text:
        if t.startswith(";Z:"):
            layers.append(float(t[3:]))
        elif t.startswith(";TYPE:"):
            kind = t[6:]
        elif t.startswith(("G0 ", "G1 ", "G2 ", "G3 ")):
            w = {p[0]: float(p[1:]) for p in t.split(";")[0].split()[1:] if p[0] in "XYZEIJ" and len(p) > 1}
            a = (pos["X"], pos["Y"], pos["Z"])
            for k in "XYZ":
                if k in w:
                    pos[k] = w[k]
            if layers:
                lines.append((len(layers) - 1, kind, a, (pos["X"], pos["Y"], pos["Z"]), w.get("E", 0.0), t[1] in "23"))
    seen = [l for l, k, a, b, e, arc in lines if e > 0 and k == "Outer wall"]
    first = min(seen)
    z0 = 0.0 if first == 0 else layers[first] - 0.2 if abs(layers[first + 1] - layers[first] - 0.2) < 1e-3 else None
    if first > 0:                                # raft: the first layer of the objects has the height of its HEIGHT tag
        i = [n for n, t in enumerate(text) if t.startswith(";Z:")][first]
        h = [float(t[8:]) for t in text[i:i + 3000] if t.startswith(";HEIGHT:")]
        ty = next(n for n, t in enumerate(text[i:]) if t == ";TYPE:Outer wall") + i
        z0 = layers[first] - float([t for t in text[i:ty + 1] if t.startswith(";HEIGHT:")][-1][8:])
    bad, stats, follow = {}, {}, []
    def fail(what, info):
        bad.setdefault(what, []).append(info)
    flow = {}
    for l, k, a, b, e, arc in lines:
        length = math.hypot(b[0] - a[0], b[1] - a[1])
        top = layers[l]
        low = layers[l - 1] if l else 0.0
        if e <= 0:
            if l > first and e == 0 and length > 2 and min(a[2], b[2]) < top - 1e-3 and k not in ("Support", "Prime tower"):
                fail("travel below the layer", (round(top, 3), a, b))
            continue
        if length < 1e-6 or l < first or arc:
            continue
        if k.startswith("Support") or k in ("Prime tower", "Skirt", "Brim"):
            continue
        for q in (a, b):
            if q[2] > top + 1e-3:
                fail("above the layer", (k, top, q))
            if q[2] < low + min_z - 1e-3 and l > first:
                fail("too low", (k, top, q))
        if l == first and (abs(a[2] - top) > 1e-3 or abs(b[2] - top) > 1e-3):
            fail("first layer not flat", (k, top, a, b))
        moved = abs(a[2] - top) > 1e-3 or abs(b[2] - top) > 1e-3
        if moved and k not in ("Outer wall", "Inner wall", "Top surface", "Ironing", "Gap infill"):
            fail("this line type must stay flat", (k, top, a, b))
        if k not in ("Outer wall", "Inner wall", "Top surface", "Ironing", "Gap infill") or l == first:
            continue
        steps = max(1, int(length / 0.2))
        for i in range(steps + 1):
            s = i / steps
            px, py, pz = (a[j] + s * (b[j] - a[j]) for j in range(3))
            name, h, slope = surface(px, py)
            if name is None or h is None:
                continue
            d = z0 + h - top                     # true surface against the top of the layer
            wall = k.endswith("wall")
            if k in ("Gap infill", "Ironing"):
                continue                         # as high as the higher side
            if wall and angle > 0 and slope > angle - 1:
                continue                         # lowered on purpose
            if d < -(top - low) + min_z - 0.005 or d > 0:
                if d > 0.06 and abs(pz - top) > 0.003 and length > 0.3:
                    fail("moved away from the surface", (name, k, top, (px, py, pz), round(d, 3)))
                continue
            stats.setdefault(name, [0, 0.0, 0.0, 0])
            st = stats[name]
            off = pz - (z0 + h)
            st[0] += 1; st[1] += abs(off); st[2] = max(st[2], abs(off)); st[3] += abs(off) > 0.03
    print(f"{path}: {len(layers)} layers, objects start at {z0:.3f}")
    for name, (n, total, worst, over) in sorted(stats.items()):
        print(f"  {name:10} {n:7} points on the surface: nozzle off by {total / max(1, n):.4f} mm on average, {worst:.3f} at most, {100 * over / max(1, n):.2f} % over 0.03")
    for what, infos in bad.items():
        print(f"  {what}: {len(infos)}, e.g. {infos[0]}")
    e = sum(e for l, k, a, b, e, arc in lines if e > 0 or True)
    print("  plastic %.1f mm, extruding moves %d" % (e, sum(1 for q in lines if q[4] > 0)))
    return bad

if __name__ == "__main__":
    if sys.argv[1] == "make":
        make(sys.argv[2], sys.argv[3], (sys.argv[4] if len(sys.argv) > 4 else "zshift") + "-")
    else:
        sys.exit(1 if check(sys.argv[2], *map(float, sys.argv[3:])) else 0)
