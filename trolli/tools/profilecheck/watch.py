#!/usr/bin/env python3
"""Looks for new values of printers we also ship, in public repositories. Read only: it changes no preset and runs nothing it downloads.
   watch.py --out FOLDER [--list watched.json]
Writes report.md and state.json into FOLDER, nothing else. With the state.json of the last run only changed printers are reported.
Exit code 0: checked, the first line of the report says whether there is news. 2: at least one source could not be checked."""
import argparse, difflib, http.client, json, os, re, sys, time, urllib.error, urllib.parse, urllib.request

import check  # beside this file

TRIES, PAUSE, MAX_WAIT, MAX_FILES, MAX_FILE, MAX_LIST = 3, 0.5, 300, 300, 2 << 20, 20 << 20
SHOWN = re.compile(r"speed|acceleration|jerk|temperature|temp$|retract|z_hop|wipe|printable|bed_|nozzle|volumetric|flow|layer_height|pressure_advance|clearance")
GCODE = re.compile(r"_gcode$")
OUR_FOLDERS = [os.path.join(check.HERE, "../../..", f) for f in ("resources/profiles", "submodules/Profiles")]


class NotChecked(Exception):
    pass


class Web:
    def __init__(self):
        self.files = 0

    def get(self, url, limit):
        error = "no answer"
        for attempt in range(TRIES):
            time.sleep(PAUSE)
            wait = 5 * (attempt + 1)
            try:
                with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "profile-watcher"}), timeout=60) as answer:
                    data = answer.read(limit + 1)
                if len(data) > limit:
                    raise NotChecked(f"answer too large: {url}")
                return data
            except urllib.error.HTTPError as e:
                error = f"HTTP {e.code}"
                if e.code not in (403, 429, 500, 502, 503, 504):
                    raise NotChecked(f"{error}: {url}") from None
                # the server says how long to wait
                if (e.headers.get("Retry-After") or "").isdigit():
                    wait = int(e.headers["Retry-After"])
                elif e.headers.get("X-RateLimit-Remaining") == "0" and (e.headers.get("X-RateLimit-Reset") or "").isdigit():
                    wait = int(e.headers["X-RateLimit-Reset"]) - int(time.time()) + 1
            except (OSError, http.client.HTTPException) as e:
                error = type(e).__name__
            if wait > MAX_WAIT:
                raise NotChecked(f"{error}, the server asks to wait {wait} s: {url}")
            if attempt + 1 < TRIES:
                time.sleep(max(wait, 0))
        raise NotChecked(f"{error} after {TRIES} tries: {url}")

    def json(self, url, limit=MAX_LIST):
        try:
            return json.loads(self.get(url, limit))
        except (ValueError, RecursionError):
            raise NotChecked(f"answer is not JSON: {url}") from None


class Remote:
    """The profile folder of one repository at one version."""
    def __init__(self, web, source):
        self.web, self.repo = web, source["repo"]
        self.folder = source["folder"].strip("/")
        if not re.fullmatch(r"[\w.-]+/[\w.-]+", self.repo):
            raise NotChecked("bad name of a repository")
        self.api = f"https://api.github.com/repos/{self.repo}"
        if source["follow"] == "latest release":
            self.version = field(web.json(f"{self.api}/releases/latest"), "tag_name")
        else:
            self.version = field(web.json(f"{self.api}/commits/{urllib.parse.quote(source['follow'], safe='')}"), "sha")
        if not re.fullmatch(r"\w[\w.+-]*", self.version):
            raise NotChecked("unexpected name of the version")
        self.hashes, self.names, self.texts = {}, {}, {}

    def list_makers(self, makers):
        # folder by folder, the list of the whole repository can be cut off
        tree = self.tree(self.version)
        for part in filter(None, self.folder.split("/")):
            tree = self.tree(self.entry(tree, part, "tree"))
        for maker in makers:
            self.hashes[f"{maker}.json"] = self.entry(tree, f"{maker}.json", "blob")
            for e in self.tree(self.entry(tree, maker, "tree"), True):
                if e.get("type") == "blob":
                    self.hashes[f"{maker}/{e['path']}"] = str(e["sha"])

    def tree(self, sha, recursive=False):
        j = self.web.json(f"{self.api}/git/trees/{urllib.parse.quote(sha, safe='')}{'?recursive=1' if recursive else ''}")
        if not isinstance(j, dict) or j.get("truncated") or not isinstance(j.get("tree"), list):
            raise NotChecked("the list of files is not complete")
        return [e for e in j["tree"] if isinstance(e, dict) and isinstance(e.get("path"), str) and "sha" in e]

    @staticmethod
    def entry(tree, name, kind):
        for e in tree:
            if e["path"] == name and e.get("type") == kind:
                return str(e["sha"])
        raise NotChecked(f"{name} was not found, the folders may have been changed")

    def file(self, path):
        # names of files come from the other side: only listed ones, inside the folder of the profiles
        if path not in self.hashes or ".." in path.split("/") or path.startswith("/") or "\\" in path:
            raise NotChecked(f"unexpected name of a file: {path[:200]!r}")
        if path not in self.texts:
            self.web.files += 1
            if self.web.files > MAX_FILES:
                raise NotChecked(f"more than {MAX_FILES} files")
            full = "/".join(filter(None, (self.folder, path)))
            j = self.web.json(f"https://raw.githubusercontent.com/{self.repo}/{urllib.parse.quote(self.version)}/{urllib.parse.quote(full)}", MAX_FILE)
            if not isinstance(j, dict):
                raise NotChecked(f"not a preset: {path[:200]!r}")
            self.texts[path] = j
        return self.texts[path]

    def path_of(self, maker, kind, name):
        """The file of a preset, from the list of the maker; None if it is not there."""
        if maker not in self.names:
            self.names[maker] = {}
            manifest = self.file(f"{maker}.json")
            for k in ("machine", "process", "filament"):
                for e in manifest.get(k + "_list") or []:
                    if isinstance(e, dict) and isinstance(e.get("name"), str) and isinstance(e.get("sub_path"), str):
                        self.names[maker][(k, e["name"])] = f"{maker}/{e['sub_path']}"
        return self.names[maker].get((kind, name))

    def chain(self, maker, kind, name, into):
        """Loads a preset with everything it inherits from or includes; `into` collects the files. Returns False if a file is missing."""
        path = self.path_of(maker, kind, name)
        if path is None or path not in self.hashes:
            return False
        if path in into:
            return True
        into[path] = self.hashes[path]
        j = self.file(path)
        others = [*check.Maker.includes(j), *([j["inherits"]] if j.get("inherits") else [])]
        return all([self.chain(maker, kind, str(o), into) for o in others])


def field(j, key):
    if not isinstance(j, dict) or not isinstance(j.get(key), str):
        raise NotChecked(f"the answer has no {key}")
    return j[key]


def flat(maker, kind, name, seen=()):
    """All settings of a preset: parent, then included presets, then own keys."""
    j = maker.find(kind, name)
    if j is None or name in seen:
        return {}
    out = flat(maker, kind, j["inherits"], (*seen, name)) if j.get("inherits") else {}
    for other in maker.includes(j):
        out.update(flat(maker, kind, other, (*seen, name)))
    out.update({k: v for k, v in j.items() if k not in check.META - {"nozzle_diameter"}})
    return out


def plain(v):
    v = [str(x) for x in v] if isinstance(v, list) else [str(v)]
    return v[0] if len(set(v)) == 1 else ", ".join(v)


def block(lines):
    """Text of others as a code block: it cannot end the block or hide something."""
    lines = ["".join(c if c.isprintable() else " " for c in l)[:300] for l in lines]
    fence = "`" * max([3, *(len(m) + 1 for l in lines for m in re.findall("`+", l))])
    return [fence + "text", *lines, fence, ""]


def compare(program, title, ours, theirs):
    out = [f"#### {title}", ""]
    values, unknown = [], []
    for key in sorted(set(ours) | set(theirs)):
        a, b = plain(ours.get(key, "(not set)")), plain(theirs.get(key, "(not set)"))
        if key in theirs and key not in program.keys and key not in check.META:
            unknown.append(f"setting {key} = {b}")
        if GCODE.search(key):
            for name in program.unknown_names(b):
                unknown.append(f"name {name} in {key}")
            # some files write the line end as \n, others are cut into a list
            x, y = (["\n".join(map(str, d.get(key, ""))) if isinstance(d.get(key), list) else str(d.get(key, ""))] for d in (ours, theirs))
            diff = list(difflib.unified_diff(x[0].splitlines(), y[0].splitlines(), "ours", "theirs", lineterm="", n=1))
            if diff:
                out += [f"{key.replace('_', ' ')}:", "", *block(diff)]
        elif a != b and SHOWN.search(key):
            values.append(f"{key}: {a} -> {b}")
    if values:
        out += ["Values, ours -> theirs:", "", *block(values)]
    if unknown:
        out += ["Not known to this program (a setting is ignored, a name in a G-code stops slicing):", "", *block(unknown)]
    return out if len(out) > 2 else [*out, "Same as ours.", ""]


def look(web, program, source, old):
    """One repository. Returns the text for the report, whether there is news, and the new state."""
    remote = Remote(web, source)
    head = [f"## {source['name']}", "", f"Version {remote.version}, last time {old.get('version', 'never looked')}.", ""]
    if old.get("version") == remote.version and old.get("printers") and set(old["printers"]) == {n for l in source["printers"].values() for n in l}:
        return [*head, "No new version.", ""], False, old
    remote.list_makers(source["printers"])
    state = {"version": remote.version, "printers": {}}
    text, same = [], []
    for maker, printers in source["printers"].items():
        ours = next((check.Maker(f, maker) for f in OUR_FOLDERS if os.path.isdir(os.path.join(f, maker))), None)
        theirs = check.Maker.__new__(check.Maker)
        theirs.presets, theirs.library = {}, None
        for printer in printers:
            before = old.get("printers", {}).get(printer)
            # all files of this printer still have the same hash: nothing to load
            if before and all(remote.hashes.get(p) == h for p, h in before.items()):
                state["printers"][printer] = before
                same.append(printer)
                continue
            files = {f"{maker}.json": remote.hashes[f"{maker}.json"]} if not before else {}
            parts, section = [("machine", printer)], []
            for kind, name in parts:
                complete = remote.chain(maker, kind, name, files)
                for path in files:
                    j = remote.texts.get(path, {})
                    if j.get("type") in ("machine", "process", "filament"):
                        theirs.presets[(j["type"], j.get("name"))] = j
                if theirs.find(kind, name) is None:
                    section += [f"The {kind} preset was not found there:", "", *block([name])]
                    continue
                if not complete:
                    section += ["A file it needs is missing there, so the comparison is not complete.", ""]
                values = flat(theirs, kind, name)
                if kind == "machine": # the process and the filament the printer starts with
                    for key, k in (("default_print_profile", "process"), ("default_filament_profile", "filament")):
                        v = values.get(key)
                        v = v[0] if isinstance(v, list) and v else v
                        if v: parts.append((k, str(v)))
                mine = flat(ours, kind, name) if ours else {}
                if ours and not mine: # renamed there: our name is in the list of old names
                    old_names = theirs.find(kind, name).get("renamed_from", [])
                    for old_name in old_names if isinstance(old_names, list) else str(old_names).split(";"):
                        mine = mine or flat(ours, kind, str(old_name).strip(' "'))
                label = {"machine": "Printer", "process": "Process", "filament": "Filament"}[kind]
                if not mine:
                    section += [f"#### {label}", "", "We have no preset with this name:", "", *block([name])]
                    continue
                section += compare(program, label, mine, values)
            files.pop(f"{maker}.json", None)
            state["printers"][printer] = files
            text += [f"### {printer}", "", *section]
    if same:
        text += ["Unchanged since last time: " + ", ".join(same) + ".", ""]
    return [*head, *text], len(same) < len(state["printers"]), state


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", required=True)
    ap.add_argument("--list", default=os.path.join(check.HERE, "watched.json"))
    args = ap.parse_args()
    with open(args.list, encoding="utf-8") as f:
        sources = json.load(f)["sources"]
    os.makedirs(args.out, exist_ok=True)
    state_file = os.path.join(args.out, "state.json")
    state = {}
    if os.path.exists(state_file):
        with open(state_file, encoding="utf-8") as f:
            state = json.load(f)
    web, program, text, news, failed = Web(), check.Program(), [], [], []
    for source in sources:
        try:
            part, new, state_of_source = look(web, program, source, state.get(source["name"], {}))
            text += part
            state[source["name"]] = state_of_source
            if new: news.append(source["name"])
        except NotChecked as e:
            failed.append(source["name"])
            text += [f"## {source['name']}", "", "**NOT CHECKED**, this says nothing about news:", "", *block([str(e)])]
    quiet = [s["name"] for s in sources if s["name"] not in news + failed]
    first = ". ".join(f"{title}: {', '.join(names)}" for title, names in (("NOT CHECKED", failed), ("News", news), ("No news", quiet)) if names)
    report = [first + ".", "", f"Looked at {time.strftime('%Y-%m-%d %H:%M')}. Differences are a reason to look, not a reason to copy: our values may be better.", "", *text]
    for name, content in (("report.md", "\n".join(report)), ("state.json", json.dumps(state, indent=1, sort_keys=True))):
        with open(os.path.join(args.out, name + ".new"), "w", encoding="utf-8") as f:
            f.write(content + "\n")
        os.replace(os.path.join(args.out, name + ".new"), os.path.join(args.out, name))
    print(first)
    return 2 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
