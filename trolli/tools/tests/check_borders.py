#!/usr/bin/env python3
"""Look for places where the nozzle prints or travels below material that is already there.

Two passes of a gradient layer have different heights, so the nozzle can come down next to a pass that is higher already.
Reads a sliced .gcode file only. It never talks to a printer. No packages needed.

  python3 check_borders.py cube.gcode [--near 0.6] [--limit 0.12] [--box XMIN XMAX YMIN YMAX]

For every move: is there material within --near mm (the reach of the flat nozzle tip) that is higher than the nozzle?
Reports the largest such overlap for printing and for travelling, and fails above --limit (0.12 mm is the most that two
passes of a 0.2 mm layer can differ) or, for travelling, above --travel-limit: on the slope of a tilted gradient the plastic
beside the nozzle is a little higher (0.057 mm at the steepest slope the slicer makes). The line that is being printed itself
does not count.
"""
import argparse
import math
import re
import sys
from collections import Counter

WORD = re.compile(r"([XYZEIJ])(-?\d*\.?\d+)")
CELL = 0.2


def moves(path):
    """(line number, tool, type, from, to, extruded) of every move; arcs as chords."""
    x = y = z = 0.0
    tool, kind, relative = 0, "", False
    with open(path, encoding="utf-8", errors="replace") as handle:
        for number, line in enumerate(handle, 1):
            if line.startswith(";TYPE:"):
                kind = line[6:].strip()
            elif line.startswith(("G90", "G91")):
                relative = line.startswith("G91")
            elif re.match(r"T\d+\s*(;|$)", line):
                tool = int(re.match(r"T(\d+)", line)[1])
            elif line.startswith(("G0 ", "G1 ", "G2 ", "G3 ")):
                v = {k: float(n) for k, n in WORD.findall(line.split(";", 1)[0])}
                if relative:
                    v.update({k: v[k] + now for k, now in (("X", x), ("Y", y), ("Z", z)) if k in v})
                end = (v.get("X", x), v.get("Y", y), v.get("Z", z))
                e = v.get("E", 0.0)
                if line[1] in "23" and ("I" in v or "J" in v):
                    cx, cy = x + v.get("I", 0.0), y + v.get("J", 0.0)
                    r, a0 = math.hypot(x - cx, y - cy), math.atan2(y - cy, x - cx)
                    turn = math.atan2(end[1] - cy, end[0] - cx) - a0
                    turn = turn % -math.tau if line[1] == "2" else turn % math.tau
                    turn = turn or (-math.tau if line[1] == "2" else math.tau)
                    n = max(1, math.ceil(abs(turn) * r / 0.5))
                    last = (x, y, z)
                    for i in range(1, n + 1):
                        a = a0 + turn * i / n
                        p = (cx + r * math.cos(a), cy + r * math.sin(a), z + (end[2] - z) * i / n)
                        yield number, tool, kind, last, p, e / n
                        last = p
                elif end != (x, y, z):
                    yield number, tool, kind, (x, y, z), end, e
                x, y, z = end


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("gcode")
    p.add_argument("--near", type=float, default=0.6)
    p.add_argument("--limit", type=float, default=0.12)
    p.add_argument("--travel-limit", type=float, default=0.06)
    p.add_argument("--box", nargs=4, type=float)
    a = p.parse_args()
    reach = int(a.near / CELL)
    around = [(i, j) for i in range(-reach, reach + 1) for j in range(-reach, reach + 1) if math.hypot(i, j) * CELL <= a.near]
    top = {}                                   # cell -> height of the plastic there
    worst = {"print": (0.0, None), "travel": (0.0, None)}
    spots = {"print": Counter(), "travel": Counter()}
    highest = -1.0
    recent = []                                # cells of this line, they enter the map when it is finished
    for number, tool, kind, p0, p1, e in moves(a.gcode):
        length = math.hypot(p1[0] - p0[0], p1[1] - p0[1])
        printing = e > 0 and length > 0
        if not printing and recent:
            for cell, height in recent:
                highest = max(highest, height)
                if height > top.get(cell, -1.0):
                    top[cell] = height
            recent = []
        if length == 0:
            continue
        if a.box and not (a.box[0] <= p1[0] <= a.box[1] and a.box[2] <= p1[1] <= a.box[3]):
            continue
        what = "print" if printing else "travel"
        n = max(1, math.ceil(length / CELL))
        for i in range(n + 1):
            t = i / n
            x, y, z = (p0[k] + (p1[k] - p0[k]) * t for k in range(3))
            cx, cy = round(x / CELL), round(y / CELL)
            for dx, dy in around if z < highest - 0.005 else ():
                over = top.get((cx + dx, cy + dy), -1.0) - z
                if over > 0.005:
                    spots[what][round(over, 2)] += 1
                    if over > worst[what][0]:
                        worst[what] = (over, (number, f"T{tool}", kind, round(x, 2), round(y, 2), round(z, 3)))
            if printing:
                recent.append(((cx, cy), z))
    good = worst["print"][0] <= a.limit + 0.005 and worst["travel"][0] <= a.travel_limit
    for what, (over, where) in worst.items():
        print(f"{what:6s} largest overlap {over:.3f} mm" + (f" at line {where[0]} {where[1]} {where[2]} x{where[3]} y{where[4]} z{where[5]}" if where else ""))
        if spots[what]:
            print("       " + ", ".join(f"{k:.2f} mm: {v}" for k, v in sorted(spots[what].items(), reverse=True)[:8]))
    print("ok" if good else "TOO CLOSE")
    return 0 if good else 1


if __name__ == "__main__":
    sys.exit(main())
