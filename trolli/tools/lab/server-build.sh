#!/usr/bin/env bash
# Runs ON THE LAPTOP SERVER ("lab"), following ~/Downloads/LAPTOP-BUILD-SERVER.md:
#   - works only in ~/lab/build/snapmaker-orca
#   - nice -n 10 (also INSIDE the container, because container processes do not inherit the caller's nice)
#   - at most 24 GB RAM, starts with -j10 (lower JOBS if memory gets tight)
#   - never touches Docker, its containers, Pi-hole or other ~/lab folders; uses its own rootless podman container
#
# Builds the customised Snapmaker Orca as a Flatpak inside a container that matches the user's PC
# (GNOME 49 runtime), then exports a .flatpak bundle.
#
#   server-build.sh test    # only check that flatpak-builder works inside the container
#   server-build.sh build   # full build -> ~/lab/build/snapmaker-orca/out/snapmaker-orca-custom.flatpak
set -euo pipefail

BASE="$HOME/lab/build/snapmaker-orca"
SRC="$BASE/snapmaker-orca-linux"
IMAGE="ghcr.io/flathub-infra/flatpak-github-actions:gnome-49"
JOBS="${JOBS:-10}"
MEM="${MEM:-24g}"
CPUS="${CPUS:-8}"
MAKEJ="${MAKEJ:-6}"   # parallel compiles inside the slicer module (10 hit the 24 GB cap and the OOM killer ended the first run)
MODE="${1:-build}"
mkdir -p "$BASE"/{state,repo,out,resume}

# Resume support: flatpak-builder keeps the build dir of a failed slicer module. Mirror its compiled
# objects into $BASE/resume so the next run continues instead of recompiling everything
# (flatpak-builder preserves file times, so make only rebuilds what changed or is missing).
LAST="$(ls -dt "$BASE"/state/build/Snapmaker_Orca-* 2>/dev/null | head -1 || true)"
if [ -n "$LAST" ] && [ -d "$LAST/build_flatpak" ]; then
  mkdir -p "$BASE/resume/build_flatpak"
  rsync -a "$LAST/build_flatpak/" "$BASE/resume/build_flatpak/"
  echo "resume: mirrored $LAST/build_flatpak"
fi

# Deterministic archive of the pristine snapshot: flatpak-builder cannot cache a module that has a local "dir" source
# (the dependency module was rebuilt from scratch on every run, ~30 min), but it can cache one built from an archive with a fixed sha256.
if [ ! -f "$BASE/pristine.tar" ]; then
  tar --sort=name --mtime='@0' --owner=0 --group=0 --numeric-owner -C "$BASE/pristine" -cf "$BASE/pristine.tar" .
fi
PRISTINE_SHA="$(sha256sum "$BASE/pristine.tar" | cut -d' ' -f1)"

# Manifest copy: only the dependency module reads the pristine snapshot, so editing slicer code never invalidates the deps cache.
USE_RESUME=0; [ -d "$BASE/resume/build_flatpak" ] && USE_RESUME=1
python3 -I - "$SRC/scripts/flatpak/io.github.Snapmaker.Snapmaker_Orca.yml" "$SRC/scripts/flatpak/custom-build.yml" "/work/pristine.tar" "$USE_RESUME" "$MAKEJ" "$PRISTINE_SHA" <<'PY'
import sys
src, dst, pristine, use_resume, makej, pristine_sha = sys.argv[1:7]
t = open(src, encoding="utf-8").read()
old = "      - type: dir \n        path: ../../\n"
first = t.index(old)                       # the orca_deps module comes first in the manifest
t = t[:first] + f"      - type: archive\n        path: {pristine}\n        archive-type: tar\n        strip-components: 0\n        sha256: {pristine_sha}\n" + t[first + len(old):]
# the slicer module is the one remaining "../../" source: restore previously compiled objects on top of it
assert t.count(old) == 1, "expected exactly one slicer source"
if use_resume == "1":
    t = t.replace(old, old + "      - type: dir\n        path: /work/resume/build_flatpak\n        dest: build_flatpak\n")
# fewer parallel compiles (memory) and keep going after a failed file (-k), so one OOM kill does not stop the rest
b1 = '--target Snapmaker_Orca -j"${FLATPAK_BUILDER_N_JOBS:-4}"'
b2 = '--target install -j"${FLATPAK_BUILDER_N_JOBS:-4}"'
assert t.count(b1) == 1 and t.count(b2) == 1
t = t.replace(b1, f"--target Snapmaker_Orca -j{makej} -- -k").replace(b2, f"--target install -j{makej}")
open(dst, "w", encoding="utf-8").write(t)
PY

RUN=(podman run --rm --name orca-build --privileged --cpus="$CPUS" --cpu-shares=2 --memory="$MEM" --memory-swap="$MEM"
     -v "$BASE":/work -w /work "$IMAGE")

if [ "$MODE" = test ]; then
  "${RUN[@]}" bash -c 'flatpak --version; flatpak-builder --version; flatpak remotes; flatpak list --columns=application,branch | grep -E "gnome.(Platform|Sdk)"; nproc'
  exit 0
fi

"${RUN[@]}" bash -c "
  set -euo pipefail
  nice -n 10 flatpak-builder --jobs=$JOBS --disable-rofiles-fuse --force-clean --keep-build-dirs --state-dir=/work/state \
    --default-branch=custom --repo=/work/repo /work/build-dir /work/snapmaker-orca-linux/scripts/flatpak/custom-build.yml
  flatpak build-bundle /work/repo /work/out/snapmaker-orca-custom.flatpak io.github.Snapmaker.Snapmaker_Orca custom
  ls -la /work/out
"
