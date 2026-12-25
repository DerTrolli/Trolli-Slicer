"""For cached builds: gives every source file an old date, and only the changed ones the date of their change.

A checkout dates all files "now", so MSBuild would compile everything again. The list of the files the
cached build was made from is kept in the build folder, with the date each file got. A changed file keeps
that date in later runs, so what a failed run did not compile again is still seen as out of date.
    python ci_mtimes.py <build folder>          before compiling one half
    python ci_mtimes.py <build folder> merged   both halves are compiled from this commit: everything is old
"""
import json, os, subprocess, sys, time

OLD = 1577836800  # 2020-01-01
build = sys.argv[1]
merged = sys.argv[2:] == ["merged"]
listing = os.path.join(build, "ci_sources.json")
out = subprocess.run(["git", "ls-files", "-s", "-z", "--recurse-submodules"], check=True, capture_output=True).stdout
before = {}
if os.path.exists(listing):
    with open(listing, encoding="utf-8") as f:
        before = json.load(f)
if merged and not before:
    sys.exit("no list of sources in " + build)
start = int(time.time())
now = {}
changed = 0
for entry in out.decode("utf-8").split("\0"):
    if not entry:
        continue
    meta, path = entry.split("\t", 1)
    sha = meta.split()[1]
    old_sha, date = before.get(path, (None, OLD))
    if before and old_sha != sha:
        changed += 1
        date = start
        if changed <= 50:
            print("changed:", ascii(path))
    elif merged:
        date = OLD
    now[path] = [sha, date]
    if os.path.exists(path):
        os.utime(path, (date, date))
# what cmake wrote is older than every compiled file (the two halves of the build are configured separately)
kinds = (".h", ".hpp", ".hxx", ".cxx", ".cpp", ".c", ".vcxproj", ".rc", ".txt", ".cmake", ".in", ".inc")
if merged:
    for folder, _, files in os.walk(build):
        for name in files:
            if name.endswith(kinds):
                os.utime(os.path.join(folder, name), (OLD, OLD))
os.makedirs(build, exist_ok=True)
with open(listing, "w", encoding="utf-8") as f:
    json.dump(now, f)
print(len(now), "files,", changed, "changed since the cached build" if before else "changed (no cached build)")
