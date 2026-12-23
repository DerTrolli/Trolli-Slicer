#!/usr/bin/env python3
"""Writes a test project (.3mf): a box painted in bands with the ladder rows of the gradient tool.

usage: make_banded_box.py BASE.3mf OUT.3mf [--variant ramp|three|two-bands|horizontal]
                          [--height MM] [--period MM] [--row MM]

BASE.3mf is any project saved for the Snapmaker U1 (only its Metadata/project_settings.config is used).

Variants (the paint states come from the same bin/step maths as src/libslic3r/GradientBake.hpp, ported here):
  ramp        filament 1 at the bottom to filament 2 at the top (default, height 10).
              With --period P it repeats 1->2->1 every P mm.
  three       1 -> 2 -> 3 from bottom to top. BASE needs 3 or more filaments.
  two-bands   two painted bands (10-40 % and 60-90 % of the height), each with its own full 1->2 ramp;
              the rest is unpainted and prints filament 1 (default height 20).
  horizontal  a 20 mm high box lying along X, --height is its length (default 20), filament 1 at -X to
              filament 2 at +X. Every layer has to use both tools.

The bottom face gets the colour of the ramp at its start and the top face the colour at its end (in the horizontal
variant these are the two end faces), so that they do not bleed the base colour into the first and last layers.

The expected outer-wall result is written next to OUT as OUT.expect.json for gcode_layers.py:
layer index -> physical filament, or a list of filaments that must all appear on that layer.
This script writes the paint states itself: it tests the slicer, not the C++ baking.
"""
import argparse, json, math, sys, zipfile

STEPS = 8
THRESHOLD = [0, 4, 2, 6, 1, 5, 3, 7]          # ladder step k prints colour B on layer j when THRESHOLD[j % 8] < k
LAYER = 0.2                                   # layer height and first layer height written into the project
HALF = 10.0                                   # half the side of the box cross-section
MAX_FILAMENTS = 64
DEFAULT_HEIGHT = {"ramp": 10.0, "three": 14.0, "two-bands": 20.0, "horizontal": 20.0}


def pattern(k):
    return "".join("2" if t < k else "1" for t in THRESHOLD)


def paint_code(state):
    if state == 0:
        return ""
    if state < 3:
        return "%X" % (state << 2)
    n = state - 3
    return "%X" % (n % 15) + "F" * (n // 15) + "C"


class Ramp:
    def __init__(self, stops, period, n_phys):
        self.stops, self.period, self.n_phys = stops, period, n_phys
        self.segments = len(stops) - (0 if period > 0 else 1)
        self.pairs = []
        for i in range(self.segments):
            pair = tuple(sorted((stops[i], stops[(i + 1) % len(stops)])))
            if pair not in self.pairs:
                self.pairs.append(pair)

    def bin(self, s, s0, s1):
        total = self.segments * STEPS
        if self.period > 0:
            pos = (s - s0) / self.period * total
        else:
            pos = min(max((s - s0) / (s1 - s0), 0.0), 1.0) * total
        return int(math.floor(pos + 0.5))     # not round(): that rounds halves to even, unlike the C++

    def state(self, s, s0, s1):
        """Painted state at position s of a ramp running from s0 to s1."""
        total = self.segments * STEPS
        b = self.bin(s, s0, s1)
        index = b % total if self.period > 0 else min(max(b, 0), total)
        segment, k = divmod(index, STEPS)
        if segment >= self.segments:
            segment, k = self.segments - 1, STEPS
        first, second = self.stops[segment], self.stops[(segment + 1) % len(self.stops)]
        a, b = min(first, second), max(first, second)
        if first > second:
            k = STEPS - k
        if k <= 0:
            return a
        if k >= STEPS:
            return b
        return self.n_phys + (STEPS - 1) * self.pairs.index((a, b)) + k

    def filament(self, state, layer):
        """Physical filament that a painted state prints on this layer. Unpainted is the object's filament 1."""
        if state == 0:
            return 1
        if state <= self.n_phys:
            return state
        pair, step = divmod(state - self.n_phys - 1, STEPS - 1)
        a, b = self.pairs[pair]
        return b if THRESHOLD[layer % STEPS] < step + 1 else a

    def definitions(self):
        rows = []
        for a, b in self.pairs:
            for k in range(1, STEPS):
                rows.append("%d,%d,1,1,%d,0,g,w,m2,z0,xa0,xb0,d0,o0,u%d,cm4,%s"
                            % (a, b, (100 * k + STEPS // 2) // STEPS, 101 + len(rows), pattern(k)))
        return ";".join(rows)


def shell_layers(cfg, side):
    layers = int(float(cfg.get(side + "_shell_layers", 0)))
    thickness = float(cfg.get(side + "_shell_thickness", 0))
    return max(layers, int(math.ceil(thickness / LAYER - 1e-9)))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("base")
    ap.add_argument("out")
    ap.add_argument("--variant", choices=sorted(DEFAULT_HEIGHT), default="ramp")
    ap.add_argument("--height", type=float, default=0.0, help="height in mm (horizontal: length)")
    ap.add_argument("--period", type=float, default=0.0, help="repeat the ramp every this many mm")
    ap.add_argument("--row", type=float, default=LAYER, help="height of one painted mesh band in mm")
    a = ap.parse_args()

    height = a.height or DEFAULT_HEIGHT[a.variant]
    horizontal = a.variant == "horizontal"
    if height <= 0 or a.row <= 0 or a.period < 0:
        sys.exit("--height and --row must be positive, --period not negative")
    if not horizontal:
        for name, value in (("--height", height), ("--row", a.row)):
            if abs(value / LAYER - round(value / LAYER)) > 1e-6:
                sys.exit("%s must be a multiple of the layer height %g mm" % (name, LAYER))

    cfg = json.loads(zipfile.ZipFile(a.base).read("Metadata/project_settings.config"))
    n_phys = len(cfg["filament_colour"])
    stops = [1, 2, 3] if a.variant == "three" else [1, 2]
    if n_phys < max(stops):
        sys.exit("the '%s' variant needs a base project with %d or more filaments, %s has %d"
                 % (a.variant, max(stops), a.base, n_phys))
    ramp = Ramp(stops, a.period, n_phys)
    if n_phys + (STEPS - 1) * len(ramp.pairs) > MAX_FILAMENTS:
        sys.exit("too many filaments: the ladder rows do not fit under %d" % MAX_FILAMENTS)

    cfg["mixed_filament_definitions"] = ramp.definitions()
    cfg["layer_height"] = "%g" % LAYER
    cfg["initial_layer_print_height"] = "%g" % LAYER
    cfg["enable_prime_tower"] = "0"
    cfg["mixed_filament_region_collapse"] = "1"
    cfg["dithering_local_z_mode"] = "0"
    cfg["mixed_filament_gradient_mode"] = "0"

    if a.variant == "two-bands":
        bands = [(0.1 * height, 0.4 * height), (0.6 * height, 0.9 * height)]
    else:
        bands = [(0.0, height)]

    def state_at(s):
        for lo, hi in bands:
            if lo <= s <= hi:
                return ramp.state(s, lo, hi)
        return 0

    # The box is always built standing on its ramp axis ...
    nrows = max(int(round(height / a.row)), 1)
    corners = [(-HALF, -HALF), (HALF, -HALF), (HALF, HALF), (-HALF, HALF)]
    verts, tris = [], []
    for r in range(nrows + 1):
        z = height * r / nrows
        verts += [(x, y, z) for x, y in corners]
    row_state = [state_at(height * (r + 0.5) / nrows) for r in range(nrows)]
    for r in range(nrows):
        for s in range(4):
            v0, v1 = r * 4 + s, r * 4 + (s + 1) % 4
            v2, v3 = v1 + 4, v0 + 4
            code = paint_code(row_state[r])
            tris += [(v0, v1, v2, code), (v0, v2, v3, code)]
    bottom_state = state_at(0.0) or 1
    top_state = state_at(height) or 1
    top = nrows * 4
    tris += [(0, 2, 1, paint_code(bottom_state)), (0, 3, 2, paint_code(bottom_state)),
             (top, top + 1, top + 2, paint_code(top_state)), (top, top + 2, top + 3, paint_code(top_state))]
    # ... and laid on its side for the horizontal ramp: (x, y, z) -> (z, x, y) keeps the triangles facing outwards
    if horizontal:
        verts = [(z - height / 2, x, y + HALF) for x, y, z in verts]

    vx = "".join('<vertex x="%.5f" y="%.5f" z="%.5f"/>' % v for v in verts)
    tx = "".join('<triangle v1="%d" v2="%d" v3="%d"%s/>' % (t[0], t[1], t[2], ' paint_color="%s"' % t[3] if t[3] else "") for t in tris)
    model = ('<?xml version="1.0" encoding="UTF-8"?>\n'
             '<model unit="millimeter" xml:lang="en-US" xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02" '
             'xmlns:BambuStudio="http://schemas.bambulab.com/package/2021">\n'
             ' <metadata name="Application">BambuStudio-2.3.5</metadata>\n <metadata name="BambuStudio:3mfVersion">1</metadata>\n'
             ' <resources><object id="1" type="model"><mesh><vertices>%s</vertices><triangles>%s</triangles></mesh></object></resources>\n'
             ' <build><item objectid="1" transform="1 0 0 0 1 0 0 0 1 135 135 0" printable="1"/></build>\n</model>\n') % (vx, tx)
    settings = ('<?xml version="1.0" encoding="UTF-8"?>\n<config>\n <object id="1">\n  <metadata key="name" value="box"/>\n'
                '  <metadata key="extruder" value="1"/>\n </object>\n <plate>\n  <metadata key="plater_id" value="1"/>\n'
                '  <model_instance><metadata key="object_id" value="1"/><metadata key="instance_id" value="0"/></model_instance>\n </plate>\n</config>\n')
    types = ('<?xml version="1.0" encoding="UTF-8"?>\n<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
             '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
             '<Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml"/></Types>\n')
    rels = ('<?xml version="1.0" encoding="UTF-8"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Target="/3D/3dmodel.model" Id="rel-1" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/></Relationships>\n')
    with zipfile.ZipFile(a.out, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("[Content_Types].xml", types)
        z.writestr("_rels/.rels", rels)
        z.writestr("3D/3dmodel.model", model)
        z.writestr("Metadata/project_settings.config", json.dumps(cfg, indent=1))
        z.writestr("Metadata/model_settings.config", settings)

    expect = {}
    if horizontal:
        # the two end faces alone put both colours on every layer
        for j in range(int(round(2 * HALF / LAYER))):
            expect[j] = [1, 2]
    else:
        n_layers = int(round(height / LAYER))
        for j in range(n_layers):
            r = min(int((j + 0.5) * LAYER * nrows / height), nrows - 1)
            expect[j] = ramp.filament(row_state[r], j)   # ladder patterns count layers from the bottom of the object
        # a painted cap also reaches into the walls of its shell layers
        bleed = [j for j in range(min(shell_layers(cfg, "bottom"), n_layers)) if ramp.filament(bottom_state, j) != expect[j]]
        bleed += [j for j in range(max(n_layers - shell_layers(cfg, "top"), 0), n_layers) if ramp.filament(top_state, j) != expect[j]]
        if bleed:
            print("warning: on layers", bleed, "the colour of the bottom or top face differs from the wall below/above it;",
                  "mismatches there can be bleeding from the face. Another --height may avoid it.")
    with open(a.out + ".expect.json", "w") as f:
        json.dump(expect, f)
    print("wrote", a.out, "variant", a.variant, "triangles", len(tris), "layers", len(expect), "ladder rows", (STEPS - 1) * len(ramp.pairs))


if __name__ == "__main__":
    main()
