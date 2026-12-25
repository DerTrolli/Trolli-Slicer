#!/usr/bin/env python3
"""Compares two folders written by trolli_preset_dump (all presets as the program loads them). Reads only.
   presetdiff.py BEFORE AFTER [--same VENDOR] [--interface EXPECTED.csv]
--same       this maker must not differ in any way
--interface  the changes of support_interface_speed must be exactly those of the table (vendor,preset,before,after)
Exit code 1 if one of the two is not the case."""
import argparse, collections, csv, os, sys

ap = argparse.ArgumentParser(); ap.add_argument("before"); ap.add_argument("after"); ap.add_argument("--same", action="append", default=[]); ap.add_argument("--interface")
a = ap.parse_args()

def load(folder, vendor):
    path = os.path.join(folder, vendor + ".txt")
    if not os.path.exists(path):
        return {}
    out = {}
    for line in open(path, encoding="utf-8", newline="\n"):
        kind, name, key, value = line.rstrip("\n").split("\t", 3)
        out[(kind, name, key)] = out.get((kind, name, key), "") + value
    return out

bad = 0; count = collections.Counter(); example = {}; interface = {}
vendors = sorted({f[:-4] for d in (a.before, a.after) for f in os.listdir(d) if f.endswith(".txt")})
for vendor in vendors:
    x, y = load(a.before, vendor), load(a.after, vendor)
    changed = [k for k in sorted(set(x) | set(y)) if x.get(k) != y.get(k)]
    if vendor in a.same:
        bad += bool(changed) or not x
        print(f"{vendor}: {len(x)} values in {len({k[:2] for k in x})} presets, {len(changed)} differ")
    for k in changed:
        count[(vendor, k[0], k[2])] += 1
        example.setdefault((vendor, k[0], k[2]), f"{k[1]}: {str(x.get(k))[:70]} -> {str(y.get(k))[:70]}")
        if k[2] == "support_interface_speed":
            interface[(vendor, k[1])] = (x.get(k), y.get(k))
for k, n in sorted(count.items()):
    print(" | ".join(k), "|", n, "|", example[k])
print(sum(count.values()), "values differ")
if a.interface:
    want = {(r["vendor"], r["preset"]): (float(r["before"]), float(r["after"])) for r in csv.DictReader(open(a.interface, encoding="utf-8"))}
    wrong = [k for k in set(want) | set(interface) if k not in want or k not in interface or
             any(abs(float(v) - w) > 0.001 for v, w in zip(interface[k], want[k]))]
    faster = [k for k, (b, c) in interface.items() if float(c) > float(b)]
    print(f"support interface speed: {len(interface)} changes, {len(want)} expected, {len(wrong)} not as expected, {len(faster)} faster")
    for k in sorted(wrong)[:20]: print("  ", k, interface.get(k), want.get(k))
    bad += bool(wrong) + bool(faster)
sys.exit(1 if bad else 0)
