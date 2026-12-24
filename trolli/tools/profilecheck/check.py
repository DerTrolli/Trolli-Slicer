#!/usr/bin/env python3
"""Looks for faults in the printer presets that stop slicing or can harm a printer. Reads only, changes nothing.
   check.py [profiles folder]
A finding is a reason to look at the preset by hand, not a proof: some printers do the missing step in a macro of their firmware."""
import collections, glob, json, os, re, sys

root = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../resources/profiles")
src = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../src/libslic3r/PrintConfig.cpp")
known = set(re.findall(r'"([a-z0-9_]+)"', open(src, encoding="utf-8").read())) if os.path.exists(src) else None
if known: # names the program puts together from parts
    known |= {f"machine_max_{a}_{b}" for a in ("speed", "acceleration", "jerk") for b in "xyze"}
    known |= {"filament_" + k for k in known if re.match(r"(retract|deretract|z_hop|wipe|long_retract)", k)}
plain = set(re.findall(r'add\("([a-z0-9_]+)",\s*co(?:Float|Floats|Int|Ints)\)', open(src, encoding="utf-8").read())) if os.path.exists(src) else set()
meta = {"type", "name", "inherits", "from", "setting_id", "instantiation", "renamed_from", "filament_id", "version", "is_custom_defined", "description",
        "url", "include", "family", "machine_tech", "model_id", "nozzle_diameter", "bed_model", "bed_texture", "hotend_model", "default_materials"}

def load(vendor):
    out = {}
    for f in glob.glob(f"{root}/{vendor}/**/*.json", recursive=True):
        try:
            j = json.load(open(f, encoding="utf-8"))
        except Exception as e:
            print(f"{vendor} | {os.path.relpath(f, root)} | file is broken: {e}")
            continue
        if isinstance(j, dict) and j.get("type") in ("machine", "process", "filament"):
            out[(j["type"], j.get("name"))] = j
    return out

library = load("OrcaFilamentLibrary")
def get(d, kind, name, key):
    seen = set()
    while name and name not in seen:
        seen.add(name)
        j = d.get((kind, name)) or library.get((kind, name))
        if j is None:
            return None
        if key in j:
            v = j[key]
            return v[0] if isinstance(v, list) and v and key not in ("compatible_printers", "printable_area") else v
        name = j.get("inherits")

# what is in the start G-code before the first push of filament
def cold(gcode):
    # a macro of the printer (START_PRINT ...) is expected to heat
    relative = False; e = 0.
    for line in gcode.replace("\\n", "\n").split("\n"):
        line = line.split(";")[0].strip()
        w = line.split()
        if not w:
            continue
        c = w[0].upper()
        if c in ("M109", "TEMPERATURE_WAIT") or not re.fullmatch(r"[GMT]\d+(\.\d+)?", c):
            return None
        if c == "M83": relative = True
        elif c == "M82": relative = False
        elif c == "G92":
            m = re.search(r"E(-?[\d.]+)", line)
            if m: e = float(m.group(1))
        elif c in ("G0", "G1"):
            m = re.search(r"E(-?\d*\.?\d+)", line)
            if m:
                v = float(m.group(1))
                if (v if relative else v - e) > 0.5:
                    return line
                if not relative: e = v
    return None

count = collections.Counter(); found = []
def say(vendor, name, text): found.append((vendor, text, name))
for vendor in sorted(os.listdir(root)):
    if not os.path.isdir(f"{root}/{vendor}") or vendor == "OrcaFilamentLibrary":
        continue
    d = load(vendor)
    for (kind, name), j in d.items():
        if j.get("inherits") and (kind, j["inherits"]) not in d and (kind, j["inherits"]) not in library:
            say(vendor, name, f"{kind}: its parent \"{j['inherits']}\" does not exist")
        if "include" in j:
            say(vendor, name, f"{kind}: uses \"include\", which this program does not know")
        if known:
            for key in j:
                if key not in known and key not in meta:
                    say(vendor, name, f"{kind}: unknown setting {key}")
        for key in plain & set(j):
            if any(isinstance(x, str) and x.strip().endswith("%") for x in (j[key] if isinstance(j[key], list) else [j[key]])):
                say(vendor, name, f"{kind}: {key} is given in percent, the program only takes a number and uses the value of the parent")
        if kind != "machine" or j.get("instantiation") != "true":
            continue
        count["printers"] += 1
        flavor = get(d, kind, name, "gcode_flavor") or "marlin"
        per_layer = str(get(d, kind, name, "before_layer_change_gcode")) + str(get(d, kind, name, "layer_change_gcode"))
        if vendor != "BBL" and flavor in ("marlin", "marlin2") and str(get(d, kind, name, "use_relative_e_distances")) != "0" and not re.search(r"G92\s*E\s*0", per_layer, re.I):
            say(vendor, name, "cannot be sliced: no G92 E0 per layer with relative extrusion")
        line = cold(str(get(d, kind, name, "machine_start_gcode") or ""))
        if line:
            say(vendor, name, "start G-code pushes filament without waiting for the nozzle to heat up")
groups = collections.defaultdict(list)
for vendor, text, name in found: groups[(vendor, text)].append(name)
for (vendor, text), names in sorted(groups.items()):
    print(f"{vendor} | {text} | {len(names)}: {', '.join(sorted(map(str, names))[:3])}{' ...' if len(names) > 3 else ''}")
print(f"{count['printers']} printers checked, {len(groups)} findings")
sys.exit(1 if groups else 0)
