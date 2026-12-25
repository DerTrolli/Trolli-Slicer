#!/usr/bin/env python3
"""Looks for faults in the printer presets that stop slicing or can harm a printer. Reads only, changes nothing.
   check.py [profiles folder] [--all]
A finding is a reason to look at the preset by hand, not a proof: some printers do the missing step in a macro of their firmware.
Three lists: findings (exit code 1 if there is one), known points that were left on purpose, and information (--all shows every line of it)."""
import collections, json, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "../../../src/libslic3r")
LIBRARY = "OrcaFilamentLibrary"
META = {"type", "name", "inherits", "include", "from", "setting_id", "instantiation", "renamed_from", "filament_id", "version", "is_custom_defined",
        "description", "url", "family", "machine_tech", "model_id", "nozzle_diameter", "bed_model", "bed_texture", "hotend_model", "default_materials"}
GCODES = {"machine": ("machine_start_gcode", "machine_end_gcode", "before_layer_change_gcode", "layer_change_gcode", "change_filament_gcode", "machine_pause_gcode",
                      "time_lapse_gcode", "template_custom_gcode", "printing_by_object_gcode", "change_extrusion_role_gcode"),
          "filament": ("filament_start_gcode", "filament_end_gcode"), "process": ()}
# Percent values that are not repaired, with the reason. Any other percent the program does not understand is a finding.
LEFT = {
    "support_object_xy_distance": "a distance on purpose in this program, the percent would bring the support too close to the object",
    "initial_layer_speed": "slow enough through the parent, or no source for a number (Chiron, Kobra 2/Max/Plus, X2, Genius Pro, FLSun SR)",
    "initial_layer_infill_speed": "the number is a sensible speed for a first layer",
    "internal_solid_infill_speed": "the percent would double the speed, nobody has tested that",
    "top_surface_speed": "the percent would double the speed, nobody has tested that",
    "bridge_speed": "the number is a sensible speed", "ironing_speed": "the number is a sensible speed",
    "sparse_infill_speed": "the number is a sensible speed", "support_speed": "the number is a sensible speed",
    "overhang_fan_speed": "a fan speed is a percent anyway", "additional_cooling_fan_speed": "a fan speed is a percent anyway",
    "complete_print_exhaust_fan_speed": "a fan speed is a percent anyway", "during_print_exhaust_fan_speed": "a fan speed is a percent anyway"}
# words of the placeholder language, src/libslic3r/PlaceholderParser.cpp
WORDS = {"if", "then", "else", "elsif", "endif", "and", "or", "not", "true", "false", "min", "max", "round", "int", "floor", "ceil", "digits", "zdigits", "random",
         "is_nil", "one_of", "empty", "size", "local", "global", "repeat", "interpolate_table", "nil", "e",
         "timestamp", "year", "month", "day", "hour", "minute", "second", "version", "user", "input_filename", "input_filename_base"}


def source(name):
    path = os.path.join(SRC, name)
    return open(path, encoding="utf-8").read() if os.path.exists(path) else ""


class Program:
    """What this program knows, read from its source."""
    def __init__(self):
        text = source("PrintConfig.cpp")
        self.keys = set(re.findall(r'"([a-z0-9_]+)"', text))
        if self.keys:  # names the program puts together from parts
            self.keys |= {f"machine_max_{a}_{b}" for a in ("speed", "acceleration", "jerk") for b in "xyze"}
            self.keys |= {"filament_" + k for k in self.keys if re.match(r"(retract|deretract|z_hop|wipe|long_retract)", k)}
        self.plain = set(re.findall(r'add\("([a-z0-9_]+)",\s*co(?:Float|Floats|Int|Ints)\)', text))
        # handle_legacy(): with a percent sign these keys are ignored
        block = re.search(r'((?:opt_key == "\w+"[\s|(]*)+)\)\s*&&\s*value\.find\("%"\)', text)
        self.erased = set(re.findall(r'"(\w+)"', block.group(1))) if block else set()
        self.interface_percent = "TROLLI_JSON_KEY_INTERFACE_PERCENT" in source("PresetBundle.cpp")
        placeholders = "".join(source(f) for f in ("GCode.cpp", "Print.cpp", "PlaceholderParser.cpp", "PrintConfig.cpp", "GCode/ToolOrdering.cpp", "GCode/ThumbnailData.cpp"))
        self.names = self.keys | WORDS | set(re.findall(r'(?:\bset|set_key_value|new_def)\(\s*"(\w+)"', placeholders))

    def unknown_names(self, gcode):
        """Names in [ ] and { } of a G-code that neither the settings nor the program provide. Slicing stops at such a name."""
        gcode = gcode.replace("\\n", "\n").replace('\\"', '"')
        own = set(re.findall(r"\b(?:local|global)\s+(\w+)", gcode)) | set(re.findall(r"[{;]\s*(\w+)\s*=[^=~]", gcode))
        out = set()
        for part in re.findall(r"\{([^{}]*)\}", gcode):
            part = re.sub(r'"[^"]*"|/[^/\n]*[a-zA-Z][^/\n]*/', " ", part)
            out |= set(re.findall(r"(?<![\w.])[A-Za-z_]\w*", part))
        out |= {n for n in re.findall(r"\[([A-Za-z_]\w*)\]", re.sub(r"\{[^{}]*\}", " ", gcode))}
        # name_0: value of the first filament; a line end can also join a name and a number
        return sorted(n for n in out - own - self.names if re.sub(r"_?\d+$", "", n) not in self.names)


class Maker:
    """All presets of one maker; `value` finds a setting like the program does: own keys, included presets, parent."""
    def __init__(self, root, vendor, library=None):
        self.presets, self.broken, self.library = {}, [], library
        for f in sorted(os.path.join(d, n) for d, _, names in os.walk(f"{root}/{vendor}") for n in names if n.endswith(".json")):
            try:
                with open(f, encoding="utf-8-sig") as file:
                    j = json.load(file)
            except (OSError, ValueError) as e:
                self.broken.append((os.path.relpath(f, root), str(e)))
                continue
            if isinstance(j, dict) and j.get("type") in ("machine", "process", "filament"):
                self.presets[(j["type"], j.get("name"))] = j

    def find(self, kind, name):
        j = self.presets.get((kind, name))
        return j if j is not None or self.library is None else self.library.presets.get((kind, name))

    @staticmethod
    def includes(j):
        names = j.get("include", [])
        return names if isinstance(names, list) else [names]

    def raw(self, kind, name, key, seen=()):
        j = self.find(kind, name)
        if j is None or name in seen:
            return None
        if key in j:
            return j[key]
        for other in reversed(self.includes(j)):
            v = self.raw(kind, other, key, (*seen, name))
            if v is not None:
                return v
        return self.raw(kind, j["inherits"], key, (*seen, name)) if j.get("inherits") else None

    def value(self, kind, name, key):
        v = self.raw(kind, name, key)
        return v[0] if isinstance(v, list) and v else v


RESET_E = re.compile(r"^[ \t]*G92[ \t]*E(0(\.0*)?|\.0+)[ \t]*(;.*)?$", re.I | re.M)


def cold(gcode, waits=()):
    """The first line of a start G-code that pushes filament without a wait for the nozzle before it."""
    relative = False; e = 0.
    for line in gcode.replace("\\n", "\n").split("\n"):
        line = line.split(";")[0].strip()
        w = line.split()
        if not w:
            continue
        c = w[0].upper()
        # a macro of the printer (START_PRINT ...) is expected to heat
        if c in ("M109", "TEMPERATURE_WAIT", *waits) or not re.fullmatch(r"[GMT]\d+(\.\d+)?", c):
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


def beyond_bed(gcode, points):
    """How far (mm) and in which line a start G-code pushes filament beyond the bed. Moves given with names or numbers from the program are skipped."""
    try:
        p = [tuple(float(v) for v in s.split("x")) for text in (points if isinstance(points, list) else [points]) for s in str(text).split(",")]
        frame = {"X": (min(c[0] for c in p), max(c[0] for c in p)), "Y": (min(c[1] for c in p), max(c[1] for c in p))}
    except (AttributeError, ValueError, IndexError):
        return 0., ""
    relative, worst = False, (0., "")
    for line in gcode.replace("\\n", "\n").split("\n"):
        line = line.split(";")[0].strip().upper()
        c = line.split()[0] if line else ""
        if c in ("G90", "G91"):
            relative = c == "G91"
        if relative or c not in ("G1", "G2", "G3") or not re.search(r"E\d*\.?\d", line):
            continue
        for axis, (low, high) in frame.items():
            m = re.search(axis + r"(-?\d+\.?\d*)(?=\s|[A-Z]|$)", line)
            if m:
                worst = max(worst, (max(low - float(m.group(1)), float(m.group(1)) - high), line))
    return worst


def bed_fault(points):
    """None if the corners of the bed enclose a plausible shape: a rectangle fills its frame, a round bed 78 percent of it."""
    points = [s for text in (points if isinstance(points, list) else [points]) for s in str(text).split(",")]
    if len(points) < 3:
        return "fewer than three corners"
    try:
        p = [tuple(float(v) for v in s.split("x")) for s in points]
        if any(len(c) != 2 for c in p): raise ValueError
    except (AttributeError, ValueError):
        return "a corner is not a pair of numbers"
    area = abs(sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(p, p[1:] + p[:1]))) / 2
    frame = (max(x for x, _ in p) - min(x for x, _ in p)) * (max(y for _, y in p) - min(y for _, y in p))
    return None if frame > 0 and area > 0.7 * frame else f"the corners fill only {100 * area / frame if frame else 0:.0f} percent of their frame"


def main():
    args = [a for a in sys.argv[1:] if a != "--all"]
    root = args[0] if args else os.path.join(HERE, "../../../resources/profiles")
    program = Program()
    lists = {"finding": collections.defaultdict(list), "left": collections.defaultdict(list), "info": collections.defaultdict(list)}
    printers = 0
    library = Maker(root, LIBRARY)
    for vendor in sorted(os.listdir(root)):
        if not os.path.isdir(f"{root}/{vendor}"):
            continue
        maker = library if vendor == LIBRARY else Maker(root, vendor, library)
        say = lambda kind, text, name: lists[kind][(vendor, text)].append(str(name))
        for file, error in maker.broken:
            say("finding", f"file is broken: {error}", file)
        for (kind, name), j in maker.presets.items():
            if j.get("inherits") and maker.find(kind, j["inherits"]) is None:
                say("finding", f"{kind}: its parent \"{j['inherits']}\" does not exist", name)
            for other in maker.includes(j):
                if maker.find(kind, other) is None:
                    say("finding", f"{kind}: includes \"{other}\", which does not exist", name)
            if program.keys:
                for key in j:
                    if key not in program.keys and key not in META:
                        say("info", f"{kind}: setting {key} is unknown and ignored", name)
            for key in sorted(program.plain & set(j)):
                percents = [x for x in (j[key] if isinstance(j[key], list) else [j[key]]) if isinstance(x, str) and x.strip().endswith("%")]
                if not percents or (key == "support_interface_speed" and program.interface_percent and isinstance(j[key], str)):
                    continue
                effect = "is ignored, the value of the parent is used" if key in program.erased else "loses its percent sign, 50% becomes 50"
                if key in LEFT:
                    say("left", f"{kind}: {key} in percent {effect} ({LEFT[key]})", name)
                else:
                    say("finding", f"{kind}: {key} in percent {effect}", name)
            if program.keys and j.get("instantiation") == "true":
                for key in GCODES[kind]:
                    gcode = maker.raw(kind, name, key)
                    for unknown in sorted({u for part in (gcode if isinstance(gcode, list) else [gcode or ""]) for u in program.unknown_names(str(part))}):
                        say("info", f"{kind}: {key} uses the unknown name {unknown}, slicing may stop there", name)
            if kind != "machine" or j.get("instantiation") != "true":
                continue
            printers += 1
            flavor = maker.value(kind, name, "gcode_flavor") or "marlin"
            # the same test as in Print::validate(): a comment does not count, and it must be a line of its own
            resets = any(RESET_E.search(str(maker.value(kind, name, key) or "")) for key in ("before_layer_change_gcode", "layer_change_gcode"))
            relative = str(maker.value(kind, name, "use_relative_e_distances")) != "0"
            if vendor != "BBL" and relative and not resets and flavor in ("marlin", "marlin2"):
                say("finding", "cannot be sliced: no G92 E0 per layer with relative extrusion", name)
            if vendor != "BBL" and not relative and resets:
                say("finding", "cannot be sliced: G92 E0 per layer with absolute extrusion", name)
            # M6 and M7 wait for nozzle and bed on Flashforge and Dremel printers; elsewhere M6 is a tool change
            if cold(str(maker.value(kind, name, "machine_start_gcode") or ""), ("M6", "M7") if vendor in ("Flashforge", "Dremel") else ()):
                say("finding", "start G-code pushes filament without waiting for the nozzle to heat up", name)
            process = maker.value(kind, name, "default_print_profile")
            if process and maker.find("process", process) is None:
                say("info", f"its default process \"{process}\" does not exist, the program takes another one", name)
            bed = maker.raw(kind, name, "printable_area") or ["0x0", "200x0", "200x200", "0x200"]
            # up to 3 mm is on purpose on several printers of Creality, Elegoo and Artillery
            distance, line = beyond_bed(str(maker.value(kind, name, "machine_start_gcode") or ""), bed)
            if distance > 5:
                say("finding", f"start G-code pushes filament {distance:g} mm beyond the bed: {line}", name)
            fault = bed_fault(bed)
            if fault:
                say("finding", f"shape of the bed: {fault}", name)

    def show(title, kind, limit=None):
        rows = sorted(lists[kind].items())
        print(f"== {title}: {len(rows)}")
        for (vendor, text), names in rows[:limit]:
            print(f"{vendor} | {text} | {len(names)}: {', '.join(sorted(names)[:3])}{' ...' if len(names) > 3 else ''}")
        if limit is not None and len(rows) > limit:
            print(f"... {len(rows) - limit} more, see --all")
    show("information", "info", None if "--all" in sys.argv else 0)
    show("known, left on purpose", "left")
    show("findings", "finding")
    print(f"{printers} printers checked, {len(lists['finding'])} findings")
    return 1 if lists["finding"] else 0


if __name__ == "__main__":
    sys.exit(main())
