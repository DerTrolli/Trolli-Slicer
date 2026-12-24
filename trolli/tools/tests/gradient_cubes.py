#!/usr/bin/env python3
"""Variants of a project with gradient cubes, and a check of the sliced colour share against the wanted one.

  gradient_cubes.py make base.3mf out.3mf [--stops 3,1,2] [--ends 0.99,0.01] [--set layer_height=0.12] [--zscale 0.5]
                    [--copy] [--turn 30 [--lock]] [--bottom-up] [--fixed]
  gradient_cubes.py check out.3mf plate.gcode [--csv prefix]

The base project has objects whose names contain "Assign" (assigned to the gradient row) and "Painted" (painted with it), both
27 mm cubes. "make" writes out.3mf.expect.json with the bed area of each cube and the course; "check" reads it.
  --circular [--repeat 20]  blends back to the first filament, every so many mm
  --turn 45  lies on its side by so many degrees, around the Y axis; with --lock the gradient was made before that and turns with it
  --bottom-up  "Always keep gradient from bottom up" is on
  --stripes  the painted cube gets three separate stripes of different height on its front instead; "joined" connects the first two
  --half   only the front half of the painted cube is painted; the rest stays in filament 4. The rear half must then print in F4 alone
  --copy   an identical copy of the assigned cube as an object of its own
  --no-gradient  the gradient row becomes a plain 50/50 mix, for comparing two versions of the slicer
  --fixed  the assigned cube uses a plain 50/50 mix instead of the gradient (its share must then stay at 50 %)
"""
import argparse
import csv
import json
import math
import re
import sys
import zipfile
from collections import defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from measure_colour_share import wall_moves  # noqa: E402

HALF = 13.5


# columns (x) and rows (z) of 1 mm on the front of the cube, counted from its corner
STRIPES = [(2, 7, 0, 27), (11, 16, 3, 13), (20, 25, 12, 24)]


def striped_cube(state, joined):
    """vertices and triangles of the 27 mm cube, its front a grid with painted stripes"""
    n = 27
    points = {}

    def at(x, y, z):
        return points.setdefault((x - HALF, y - HALF, z - HALF), len(points))

    faces = []
    for i in range(n):
        for k in range(n):
            painted = any(x0 <= i < x1 and z0 <= k < z1 for x0, x1, z0, z1 in STRIPES) or (joined and 7 <= i < 11 and 7 <= k < 9)
            a, b, c, d = at(i, 0, k), at(i + 1, 0, k), at(i + 1, 0, k + 1), at(i, 0, k + 1)
            faces += [(a, b, c, painted), (a, c, d, painted)]
    back = [at(0, n, 0), at(n, n, 0), at(n, n, n), at(0, n, n)]
    faces += [(back[0], back[2], back[1], False), (back[0], back[3], back[2], False)]
    for i in range(n):  # fans, so that no vertex of the grid lies in the middle of an edge
        faces.append((at(i + 1, 0, 0), at(i, 0, 0), back[0], False))
        faces.append((at(i, 0, n), at(i + 1, 0, n), back[3], False))
        faces.append((at(0, 0, i), at(0, 0, i + 1), back[0], False))
        faces.append((at(n, 0, i + 1), at(n, 0, i), back[1], False))
    faces += [(at(n, 0, 0), back[0], back[1], False), (at(n, 0, n), back[2], back[3], False),
              (at(0, 0, n), back[3], back[0], False), (at(n, 0, n), back[1], back[2], False)]
    text = "    <vertices>\n" + "".join(f'     <vertex x="{x}" y="{y}" z="{z}"/>\n' for x, y, z in points) + "    </vertices>\n    <triangles>\n"
    text += "".join(f'     <triangle v1="{a}" v2="{b}" v3="{c}"' + (f' paint_color="{state}"' if p else "") + "/>\n" for a, b, c, p in faces)
    return text + "    </triangles>\n"


def half_cube(state):
    """a 27 mm cube made of a front half that is painted and a rear half that is not"""
    v = [(x, y, z) for y in (-HALF, 0.0, HALF) for x, z in ((-HALF, -HALF), (HALF, -HALF), (HALF, HALF), (-HALF, HALF))]
    faces = [(0, 1, 2, True), (0, 2, 3, True), (8, 10, 9, False), (8, 11, 10, False)]
    for row, painted in ((0, True), (4, False)):
        for i in range(4):
            a, b = row + i, row + (i + 1) % 4
            faces += [(a, a + 4, b + 4, painted), (a, b + 4, b, painted)]
    text = "    <vertices>\n" + "".join(f'     <vertex x="{x}" y="{y}" z="{z}"/>\n' for x, y, z in v) + "    </vertices>\n    <triangles>\n"
    text += "".join(f'     <triangle v1="{a}" v2="{b}" v3="{c}"' + (f' paint_color="{state}"' if p else "") + "/>\n" for a, b, c, p in faces)
    return text + "    </triangles>\n"


def make(args):
    with zipfile.ZipFile(args.base) as z:
        files = {i.filename: z.read(i.filename) for i in z.infolist()}
    cfg = json.loads(files["Metadata/project_settings.config"])
    rows = cfg["mixed_filament_definitions"].split(";")
    row = next(i for i, r in enumerate(rows) if ",cm3," in r)
    parts = rows[row].split(",")
    stops = [int(s) for s in args.stops.split(",")]
    start, end = (float(v) for v in args.ends.split(","))
    parts[0], parts[1] = str(stops[0]), str(stops[1])
    parts = [("g" + ("".join(map(str, stops)) if len(stops) > 2 else "")) if re.fullmatch(r"g[\d/]*", p) else p for p in parts]
    parts = [f"r1/{start:.4f}/{end:.4f}" if p.startswith("r1/") else p for p in parts]
    rows[row] = ",".join(parts)
    if args.circular or args.bottom_up:
        parts.append(f"q{int(args.circular)}/{args.repeat:g}" + ("/1" if args.bottom_up else ""))
        rows[row] = ",".join(parts)
    if args.no_gradient:
        rows[row] = ",".join("z0" if p == "z2" else "cm0" if p == "cm3" else p for p in parts if not p.startswith("r1/"))
    physical = len(cfg["filament_colour"])
    if args.fixed:
        rows.append("1,2,1,1,50,0,g,w,m0,z0,xa0,xb0,d0,o0,u900,cm0")
    cfg["mixed_filament_definitions"] = ";".join(rows)
    for item in args.set:
        key, value = item.split("=", 1)
        if key not in cfg:
            sys.exit(f"unknown setting {key}")
        cfg[key] = [value] * len(cfg[key]) if isinstance(cfg[key], list) else value
    files["Metadata/project_settings.config"] = json.dumps(cfg, indent=4).encode()

    model = files["3D/3dmodel.model"].decode()
    settings = files["Metadata/model_settings.config"].decode()
    names = dict(re.findall(r'<object id="(\d+)">\s*<metadata key="name" value="([^"]*)"', settings))
    if args.fixed:
        oid = next(o for o, n in names.items() if "Assign" in n)
        settings = re.sub(rf'(<object id="{oid}">.*?key="extruder" value=")\d+', rf"\g<1>{physical + len(rows)}", settings, count=1, flags=re.S)
    if args.copy:
        oid = next(o for o, n in names.items() if "Assign" in n)
        block = re.search(rf'  <object id="{oid}" .*?</object>\n', model, re.S).group(0)
        clone = block.replace(f'<object id="{oid}"', '<object id="98"', 1).replace("0000-b206", "0099-b206").replace("61cb", "61cc")
        model = model.replace(block, block + clone)
        item = re.search(rf'  <item objectid="{oid}".*?/>\n', model).group(0)
        copied = re.sub(r'transform="1 0 0 0 1 0 0 0 1 (\S+) (\S+)', lambda m: f'transform="1 0 0 0 1 0 0 0 1 {m[1]} {float(m[2]) + 60:.4f}', item)
        copied = copied.replace(f'objectid="{oid}"', 'objectid="98"').replace("b1ec", "b1ed")
        model = model.replace(item, item + copied)
        block = re.search(rf'  <object id="{oid}">.*?</object>\n', settings, re.S).group(0)
        settings = settings.replace(block, block + block.replace(f'<object id="{oid}">', '<object id="98">').replace("Assign", "Copied Assign"))
        inst = re.search(rf'    <model_instance>\s*<metadata key="object_id" value="{oid}"/>.*?</model_instance>\n', settings, re.S).group(0)
        settings = settings.replace(inst, inst + inst.replace(f'value="{oid}"', 'value="98"').replace('"identify_id" value="', '"identify_id" value="9'))
        names["98"] = "Copied Assign"

    if args.stripes or args.half:
        path = next(n for n in files if n.startswith("3D/Objects/") and "Painted" in n)
        text = files[path].decode()
        state = re.search(r'paint_color="([^"]+)"', text).group(1)
        files[path] = re.sub(r"[ ]*<vertices>.*</triangles>\n", lambda _: half_cube(state) if args.half else striped_cube(state, args.stripes == "joined"), text, flags=re.S).encode()

    if args.lock:
        for oid, name in names.items():
            if "Assign" in name or "Painted" in name:
                settings = re.sub(rf'(<object id="{oid}">.*?<part id="\d+" subtype="normal_part">\n)',
                                  rf'\g<1>      <metadata key="gradient_anchors" value="{physical + row + 1}:0,0,1"/>\n', settings, count=1, flags=re.S)
    ca, sa = math.cos(math.radians(args.turn)), math.sin(math.radians(args.turn))
    boxes, axes = {}, {}

    def place(m):
        oid, x, y = m[2], float(m[3]), float(m[4])
        name = names[oid]
        kind = "copy" if name.startswith("Copied") else "assigned" if "Assign" in name else "painted" if "Painted" in name else None
        # turned around the Y axis: the top edge of a turned cube is a line, so the ends of the gradient are thin
        h = HALF * args.zscale
        lift = abs(sa) * HALF + abs(ca) * h
        if kind:
            reach = abs(ca) * HALF + abs(sa) * h + 2
            boxes[kind] = [x - reach, x + reach, y - HALF - 2, y + HALF + 2, 2 * lift]
            if args.lock and not args.bottom_up:  # along the axis of the model: direction, middle, half the length
                axes[kind] = [sa, ca, x, lift, h]
        s = args.zscale
        return f'{m[1]}transform="{ca:.6f} 0 {-sa:.6f} 0 1 0 {sa * s:.6f} 0 {ca * s:.6f} {x} {y} {lift:.6f}"'

    model = re.sub(r'(<item objectid="(\d+)"[^>]*?)transform="1 0 0 0 1 0 0 0 1 (\S+) (\S+) [\d.]+"', place, model)
    files["3D/3dmodel.model"] = model.encode()
    files["Metadata/model_settings.config"] = settings.encode()
    with zipfile.ZipFile(args.out, "w", zipfile.ZIP_DEFLATED) as z:
        for name, data in files.items():
            z.writestr(name, data)
    order = stops if start >= end or len(stops) > 2 else stops[::-1]
    lo, hi = (0.0, 1.0) if len(stops) > 2 else (1 - max(start, end), 1 - min(start, end))
    lo, hi = (0.0 if lo < 0.015 else lo), (1.0 if hi > 0.985 else hi)
    json.dump({"boxes": boxes, "axes": axes, "stripes": args.stripes, "half": args.half, "zscale": args.zscale, "stops": order, "first": lo, "last": hi, "circular": args.circular, "repeat": args.repeat, "fixed": args.fixed, "raft": float(cfg.get("raft_layers", 0)) > 0,
               "first_layer": float(cfg["initial_layer_print_height"])}, open(args.out + ".expect.json", "w"), indent=1)


def wanted(expect, z, height):
    """share of each filament at z mm of height mm"""
    stops, n = expect["stops"], len(expect["stops"])
    share = defaultdict(float)
    if expect.get("circular"):
        t = z / expect["repeat"] % 1.0 if expect["repeat"] else min(max(z / height, 0.0), 1.0)
        k = min(int(t * n), n - 1)
        share[stops[k]] += 1 - (t * n - k)
        share[stops[(k + 1) % n]] += t * n - k
        return share
    s = min(max(z / height, 0.0), 1.0) * (n - 1)
    k = min(int(s), n - 2)
    u = s - k
    if n == 2:
        u = expect["first"] + (expect["last"] - expect["first"]) * u
    share[stops[k]] += 1 - u
    share[stops[k + 1]] += u
    return share


def check(args):
    expect = json.load(open(args.project + ".expect.json"))
    moves = list(wall_moves(args.gcode, 0.5 if expect.get("axes") or expect.get("stripes") else math.inf))
    ok = True
    for kind, (x0, x1, y0, y1, height) in expect["boxes"].items():
        mine = [m for m in moves if x0 <= m[1] <= x1 and y0 <= m[2] <= y1]
        if kind == "painted" and expect.get("half"):
            middle = (y0 + y1) / 2
            for what, rows in (("walls", mine), ("top", None), ("bottom", None)):
                rows = rows or [m for m in wall_moves(args.gcode, 0.5, (what + " surface",)) if x0 <= m[1] <= x1 and y0 <= m[2] <= y1]
                rear = sum(m[4] for m in rows if m[2] > middle + 1)
                wrong = sum(m[4] for m in rows if m[2] > middle + 1 and m[0] != 3)
                ok &= rear > 0 and wrong == 0
                print(f"rear half {'ok  ' if rear > 0 and wrong == 0 else 'FAIL'} {what}: {wrong:.2f} of {rear:.2f} mm not in F4")
            mine = [m for m in mine if m[2] < middle - 1]
        if kind == "painted" and expect.get("stripes"):
            ok &= stripes(expect, mine)
            continue
        if not mine:
            print(f"{kind}: NO WALLS FOUND"); ok = False; continue
        bottom = min(m[3] for m in mine) - expect["first_layer"] / 2 if expect["raft"] else 0.0
        steps, target, total = defaultdict(lambda: defaultdict(float)), defaultdict(lambda: defaultdict(float)), defaultdict(float)
        fixed = kind == "assigned" and expect["fixed"]
        axis = expect.get("axes", {}).get(kind)
        if axis:
            height = 2 * axis[4]
        for tool, x, _, z, e in mine:
            z -= bottom
            if z < expect["first_layer"]:
                continue
            if axis:
                z = min(max((x - axis[2]) * axis[0] + (z - axis[3]) * axis[1] + axis[4], 0.0), height - 1e-6)
            step = int(z // 2)
            if (step + 1) * 2 > height + 1e-6:
                continue
            steps[step][tool + 1] += e
            total[step] += e
            for filament, share in ({1: 0.5, 2: 0.5} if fixed else wanted(expect, z, height)).items():
                target[step][filament] += share * e
        filaments = sorted({f for s in steps.values() for f in s} | set(expect["stops"]))
        errors, table = [], []
        for step in sorted(steps):
            got = [steps[step][f] / total[step] for f in filaments]
            want = [target[step][f] / total[step] for f in filaments]
            errors.append(max(abs(a - b) for a, b in zip(got, want)))
            table.append([2 * step + 1] + [round(v, 4) for v in got + want])
        if not table:
            shares = defaultdict(float)
            for tool, _, _, _, e in mine:
                shares[tool + 1] += e
            print(f"{kind:9s} too low for a full 2 mm step, not judged; whole height: "
                  + ", ".join(f"F{f} {v / sum(shares.values()):.0%}" for f, v in sorted(shares.items())))
            continue
        first, last = table[0][1:1 + len(filaments)], table[-1][1:1 + len(filaments)]
        good = max(errors) <= 0.10 and sum(errors) / len(errors) <= 0.03
        end = expect["stops"][0 if expect.get("circular") else -1]
        ends = (first[filaments.index(expect["stops"][0])], last[filaments.index(end)])
        ok &= good
        print(f"{kind:9s} {'ok  ' if good else 'FAIL'} steps={len(errors)} worst={max(errors):.1%} mean={sum(errors) / len(errors):.1%} "
              f"first step {ends[0]:.0%} F{expect['stops'][0]}, last step {ends[1]:.0%} F{end}")
        if args.csv:
            with open(f"{args.csv}-{kind}.csv", "w", newline="") as f:
                w = csv.writer(f)
                w.writerow(["mm"] + [f"F{n} printed" for n in filaments] + [f"F{n} wanted" for n in filaments])
                w.writerows(table)
        ok &= faces(args, expect, kind)
    return 0 if ok else 1


def stripes(expect, moves):
    """every painted stripe on the front runs through all colours between its own ends; standing models, tilted ones and models on their side"""
    x0, x1, y0, _, _ = expect["boxes"]["painted"]
    ok, scale = True, expect["zscale"]
    axis, front = expect.get("axes", {}).get("painted"), y0 + 2
    placed = []  # tool, millimetres across the front of the model, millimetres along the axis of the model, extruded
    for tool, x, y, z, e in moves:
        if y >= front + 0.4 or z <= expect["first_layer"]:
            continue
        if axis:  # (direction x, direction z, middle x, middle z, half the length); the model is turned around Y
            dx, dz = x - axis[2], z - axis[3]
            placed.append((tool, HALF + dx * axis[1] - dz * axis[0], dx * axis[0] + dz * axis[1] + axis[4], e))
        else:
            placed.append((tool, x - (x0 + x1) / 2 + HALF, z, e))
    for number, (c0, c1, r0, r1) in enumerate(STRIPES, 1):
        low, high = r0 * scale, r1 * scale
        if expect["stripes"] == "joined" and number == 2:
            low, high = STRIPES[0][2] * scale, STRIPES[0][3] * scale
        steps, target = defaultdict(lambda: defaultdict(float)), defaultdict(lambda: defaultdict(float))
        for tool, across, z, e in placed:
            if c0 + 1 <= across <= c1 - 1 and r0 * scale + 0.3 < z < r1 * scale - 0.3:
                step = int((z - r0 * scale) // 2)
                steps[step][tool + 1] += e
                for filament, share in wanted(expect, z - low, high - low).items():
                    target[step][filament] += share * e
        if not steps:
            print(f"stripe {number}: NO WALLS FOUND"); ok = False; continue
        errors = []
        for step in sorted(steps):
            total = sum(steps[step].values())
            if total > 0.3 * max(sum(s.values()) for s in steps.values()):
                errors.append(max(abs(steps[step][f] - target[step][f]) / total for f in set(steps[step]) | set(target[step])))
        good = max(errors) <= 0.15 and sum(errors) / len(errors) <= 0.05
        ok &= good
        print(f"stripe {number}  {'ok  ' if good else 'FAIL'} {r0 * scale:.0f} to {r1 * scale:.0f} mm: steps={len(errors)} worst={max(errors):.1%} mean={sum(errors) / len(errors):.1%}")
    return ok


def faces(args, expect, kind):
    """top and bottom faces of a model that lies on its side: the colours along them, in steps of 4 mm"""
    axis = expect.get("axes", {}).get(kind)
    if not axis or abs(axis[0]) < 0.99 or (kind == "assigned" and expect["fixed"]):
        return True
    good = True
    x0, x1, y0, y1, _ = expect["boxes"][kind]
    for name in ("top surface", "bottom surface"):
        steps = defaultdict(lambda: defaultdict(float))
        target, height = defaultdict(lambda: defaultdict(float)), 2 * axis[4]
        for tool, x, y, _, e in wall_moves(args.gcode, 0.5, (name,)):
            if x0 <= x <= x1 and y0 <= y <= (y1 if kind != "painted" or not expect.get("half") else (y0 + y1) / 2 - 1):
                at = min(max((x - axis[2]) * axis[0] + axis[4], 0.0), height - 1e-6)
                steps[int(at // 4)][tool + 1] += e
                for filament, share in wanted(expect, at, height).items():
                    target[int(at // 4)][filament] += share * e
        if not steps:
            print(f"{kind:9s} no {name}"); good = False; continue
        errors = []
        for step in steps:
            total = sum(steps[step].values())
            errors.append(max(abs(steps[step][f] - target[step][f]) / total for f in set(steps[step]) | set(target[step])))
        fine = max(errors) <= 0.15 and sum(errors) / len(errors) <= 0.06
        good &= fine
        print(f"{kind:9s} {'ok  ' if fine else 'FAIL'} {name}: steps={len(errors)} worst={max(errors):.1%} mean={sum(errors) / len(errors):.1%}")
    return good


p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
sub = p.add_subparsers(dest="mode", required=True)
m = sub.add_parser("make")
m.add_argument("base"); m.add_argument("out")
m.add_argument("--stops", default="3,1"); m.add_argument("--ends", default="0.99,0.01")
m.add_argument("--set", action="append", default=[]); m.add_argument("--zscale", type=float, default=1.0)
m.add_argument("--turn", type=float, default=0.0); m.add_argument("--copy", action="store_true"); m.add_argument("--fixed", action="store_true")
m.add_argument("--no-gradient", action="store_true"); m.add_argument("--lock", action="store_true"); m.add_argument("--bottom-up", action="store_true")
m.add_argument("--circular", action="store_true"); m.add_argument("--repeat", type=float, default=0.0)
m.add_argument("--half", action="store_true"); m.add_argument("--stripes", choices=("apart", "joined"))
c = sub.add_parser("check")
c.add_argument("project"); c.add_argument("gcode"); c.add_argument("--csv")
a = p.parse_args()
sys.exit(make(a) if a.mode == "make" else check(a))
