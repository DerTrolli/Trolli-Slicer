#!/usr/bin/env python3
"""Measure how much of each filament the outer walls use along a direction.

Reads a sliced .gcode file only. It never talks to a printer. No packages needed.

  python3 measure_colour_share.py cube.gcode --box 90 120 80 110
  python3 measure_colour_share.py cube.gcode --box 90 120 80 110 --dir 1 0 0 --csv out.csv
  python3 measure_colour_share.py cube.gcode --list

--box   xmin xmax ymin ymax on the bed (mm): measure one object only
--dir   direction of the gradient in printer coordinates (default 0 0 1 = bottom to top)
--bin   length of one step along that direction (default 2 mm)
--list  print the bed area of the outer walls of every tool, to find the boxes

Limits: needs relative extrusion (M83) and arc fitting off. A move's middle point decides its step.
"""
import argparse
import csv
import math
import re
import sys
from collections import defaultdict

WORD = re.compile(r"([XYZEF])(-?\d*\.?\d+)")


def wall_moves(path, longest=math.inf, types=("outer wall", "overhang wall")):
    """Yield (tool, x, y, z, extruded mm) for the middle of every extruding outer-wall move (or of other `types`), in pieces of `longest` mm at most."""
    x = y = z = 0.0
    tool = 0
    height = 0.2
    outer = wiping = relative = False
    arcs = 0
    with open(path, encoding="utf-8", errors="replace") as handle:
        for line in handle:
            if line.startswith(";"):
                if line.startswith(";TYPE:"):
                    outer = line[6:].strip().lower() in types
                elif line.startswith(";HEIGHT:"):
                    height = float(line[8:])
                elif line.startswith(";WIPE_START"):
                    wiping = True
                elif line.startswith(";WIPE_END"):
                    wiping = False
                continue
            code = line.split(";", 1)[0].strip()
            if code.startswith("M83"):
                relative = True
            elif code.startswith("M82"):
                relative = False
            elif re.fullmatch(r"T\d+", code):
                tool = int(code[1:])
            elif code.startswith(("G2 ", "G3 ")):
                values = {key: float(value) for key, value in WORD.findall(code)}
                if outer and not wiping and values.get("E", 0.0) > 0:
                    arcs += 1
                x, y, z = values.get("X", x), values.get("Y", y), values.get("Z", z)
            elif code.startswith(("G0 ", "G1 ")):
                values = {key: float(value) for key, value in WORD.findall(code)}
                nx, ny, nz = values.get("X", x), values.get("Y", y), values.get("Z", z)
                extruded = values.get("E", 0.0)
                if outer and not wiping and extruded > 0 and (nx != x or ny != y):
                    if not relative:
                        sys.exit("This file uses absolute extrusion (M82), which this script can't read.")
                    n = max(1, math.ceil(math.hypot(nx - x, ny - y) / longest))
                    for i in range(n):
                        t = (i + 0.5) / n
                        yield tool, x + (nx - x) * t, y + (ny - y) * t, z + (nz - z) * t - height / 2, extruded / n
                x, y, z = nx, ny, nz
    if arcs:
        print(f"Warning: {arcs} outer-wall arc moves were ignored. Turn arc fitting off.", file=sys.stderr)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("gcode")
    parser.add_argument("--box", nargs=4, type=float, metavar=("XMIN", "XMAX", "YMIN", "YMAX"))
    parser.add_argument("--dir", nargs=3, type=float, default=(0.0, 0.0, 1.0), metavar=("X", "Y", "Z"))
    parser.add_argument("--bin", type=float, default=2.0)
    parser.add_argument("--csv")
    parser.add_argument("--list", action="store_true")
    args = parser.parse_args()

    length = math.hypot(*args.dir)
    if length == 0 or args.bin <= 0:
        parser.error("--dir must not be zero and --bin must be positive")
    direction = [value / length for value in args.dir]

    if args.list:
        cells = defaultdict(float)
        for tool, x, y, _, extruded in wall_moves(args.gcode):
            cells[(tool, int(x // 10) * 10, int(y // 10) * 10)] += extruded
        print("tool  x      y      filament mm (10 mm squares)")
        for (tool, x, y), amount in sorted(cells.items()):
            print(f"T{tool}    {x:<6} {y:<6} {amount:.1f}")
        return

    steps = defaultdict(lambda: defaultdict(float))
    tools = set()
    for tool, x, y, z, extruded in wall_moves(args.gcode, args.bin / 4):
        if args.box and not (args.box[0] <= x <= args.box[1] and args.box[2] <= y <= args.box[3]):
            continue
        position = x * direction[0] + y * direction[1] + z * direction[2]
        steps[math.floor(position / args.bin)][tool] += extruded
        tools.add(tool)
    if not steps:
        sys.exit("No outer-wall moves found. Check --box with --list.")

    names = sorted(tools)
    rows = []
    for step in sorted(steps):
        total = sum(steps[step].values())
        rows.append([round((step + 0.5) * args.bin, 3)] + [round(steps[step][tool] / total, 4) for tool in names])
    print("position mm  " + "  ".join(f"T{tool:<5}" for tool in names))
    for row in rows:
        print(f"{row[0]:>11.2f}  " + "  ".join(f"{share:6.1%}" for share in row[1:]))
    if args.csv:
        with open(args.csv, "w", newline="", encoding="utf-8") as handle:
            writer = csv.writer(handle)
            writer.writerow(["position_mm"] + [f"T{tool}" for tool in names])
            writer.writerows(rows)


if __name__ == "__main__":
    main()
