"""For cached builds: gives every source file an old date, and only the changed ones today's date.

A checkout dates all files "now", so MSBuild would compile everything again. The list of the files the
cached build was made from is kept in the build folder.   python ci_mtimes.py <build folder>
"""
import json, os, subprocess, sys

OLD = 1577836800  # 2020-01-01
build = sys.argv[1]
listing = os.path.join(build, "ci_sources.json")
out = subprocess.run(["git", "ls-files", "-s", "-z", "--recurse-submodules"], check=True, capture_output=True).stdout
now = {}
for entry in out.decode("utf-8").split("\0"):
    if entry:
        meta, path = entry.split("\t", 1)
        now[path] = meta.split()[1]
before = {}
if os.path.exists(listing):
    with open(listing, encoding="utf-8") as f:
        before = json.load(f)
changed = 0
for path, sha in now.items():
    if before and before.get(path) != sha:
        changed += 1
        print("changed:", path) if changed <= 50 else None
        os.utime(path) if os.path.exists(path) else None
    elif os.path.exists(path):
        os.utime(path, (OLD, OLD))
# what cmake wrote is older than every compiled file (the two halves of the build are configured separately)
kinds = (".h", ".hpp", ".hxx", ".cxx", ".cpp", ".c", ".vcxproj", ".rc", ".txt", ".cmake", ".in", ".inc")
if before:
    for folder, _, files in os.walk(build):
        for name in files:
            if name.endswith(kinds):
                os.utime(os.path.join(folder, name), (OLD, OLD))
os.makedirs(build, exist_ok=True)
with open(listing, "w", encoding="utf-8") as f:
    json.dump(now, f)
print(len(now), "files,", changed, "changed since the cached build" if before else "changed (no cached build)")
