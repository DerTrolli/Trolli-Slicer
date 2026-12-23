#!/usr/bin/env python3
"""Which tool prints the outer wall on each layer, and how many tool changes the file has.

usage: gcode_layers.py plate_1.gcode [expect.json]

expect.json maps a layer index to a tool number (that tool alone prints the outer wall) or to a list of tool numbers
(exactly these print it).
"""
import collections, json, re, sys


def parse(path):
    tool, layer, feature, changes = 0, -1, "", 0
    walls = collections.defaultdict(set)
    for line in open(path, encoding="utf-8", errors="replace"):
        if line.startswith(";LAYER_CHANGE"):
            layer += 1
        elif line.startswith(";TYPE:"):
            feature = line[6:].strip()
        else:
            m = re.match(r"T(\d+)\b", line)
            if m and int(m.group(1)) < 64:
                if layer >= 0 and int(m.group(1)) != tool:
                    changes += 1
                tool = int(m.group(1))
            elif layer >= 0 and feature == "Outer wall" and line.startswith("G1 ") and " E" in line and ("X" in line or "Y" in line):
                walls[layer].add(tool + 1)
    return walls, changes, layer + 1


def main():
    walls, changes, layers = parse(sys.argv[1])
    seq = "".join("".join(str(t) for t in sorted(walls.get(i, []))) or "-" for i in range(layers))
    print("layers", layers, "tool changes", changes)
    print("outer wall tool per layer:", seq)
    if len(sys.argv) > 2:
        expect = {int(k): v for k, v in json.load(open(sys.argv[2])).items()}
        bad = [i for i, v in expect.items() if walls.get(i, set()) != set(v if isinstance(v, list) else [v])]
        print("mismatching layers:", len(bad), "of", len(expect), bad[:20])
        sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
