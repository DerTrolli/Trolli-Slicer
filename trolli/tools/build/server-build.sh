#!/usr/bin/env bash
# Builds Trolli Slicer as a Flatpak inside a podman container (GNOME 49 runtime) and exports a .flatpak bundle.
# Meant for a separate Linux build machine, but works on any host with rootless podman.
#
# Layout under $BASE (default ~/build/trolli-slicer):
#   snapmaker-orca-linux/   a checkout of this repository, cloned with --recurse-submodules
#   pristine/               copy of cmake/ and deps/ (only the dependency module reads it, so code edits keep its cache)
#
#   server-build.sh test    # only check that flatpak-builder works inside the container
#   server-build.sh compile # compile and run the gradient tests only, nothing is packaged
#   server-build.sh build   # full build -> $BASE/out/trolli-slicer.flatpak (the gradient tests run on the way)
# Tune with JOBS, MAKEJ, MEM, CPUS (10 parallel compiles ran out of memory at 24 GB).
set -euo pipefail

BASE="${BASE:-$HOME/build/trolli-slicer}"
BRANCH="${BRANCH:-trolli}"   # flatpak branch of the built app
SRC="$BASE/snapmaker-orca-linux"
IMAGE="ghcr.io/flathub-infra/flatpak-github-actions:gnome-49"
JOBS="${JOBS:-10}"
MEM="${MEM:-24g}"
MEMSWAP="${MEMSWAP:-$MEM}"   # memory and swap together; the same as MEM means no swap
CPUS="${CPUS:-8}"
MAKEJ="${MAKEJ:-6}"   # parallel compiles inside the slicer module (10 hit the 24 GB cap and the OOM killer ended the first run)
MODE="${1:-build}"
mkdir -p "$BASE"/{state,repo,out,resume}
# the printer profiles are a git submodule and the build sandbox has no network to fetch them
if [ ! -f "$SRC/submodules/Profiles/Snapmaker.json" ]; then git -C "$SRC" submodule update --init submodules/Profiles; fi
if [ ! -d "$BASE/pristine" ]; then mkdir -p "$BASE/pristine"; cp -a "$SRC/cmake" "$SRC/deps" "$BASE/pristine/"; fi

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
# the gradient tests are built and run right after the program; a failing test stops the build
line = next(l for l in t.splitlines() if b1 in l)
indent = line[:len(line) - len(line.lstrip())]
tests = (f"{indent}CXXFLAGS=-std=gnu++20 cmake --build build_flatpak --target trolli_gradient_tests -j{makej}\n"
         f"{indent}./build_flatpak/trolli_tests/trolli_gradient_tests\n")
t = t.replace(line + "\n", line + "\n" + tests)
assert t.count("-DBUILD_TESTS=OFF") == 1
t = t.replace("-DBUILD_TESTS=OFF", "-DBUILD_TESTS=OFF -DTROLLI_TESTS=ON")
t = t.replace(b1, f"--target Snapmaker_Orca -j{makej} -- -k").replace(b2, f"--target install -j{makej}")
open(dst, "w", encoding="utf-8").write(t)
PY

RUN=(podman run --rm --name orca-build --privileged --cpus="$CPUS" --cpu-shares=2 --memory="$MEM" --memory-swap="$MEMSWAP"
     -v "$BASE":/work -w /work "$IMAGE")

if [ "$MODE" = test ]; then
  "${RUN[@]}" bash -c 'flatpak --version; flatpak-builder --version; flatpak remotes; flatpak list --columns=application,branch | grep -E "gnome.(Platform|Sdk)"; nproc'
  exit 0
fi

if [ "$MODE" = compile ]; then
  "${RUN[@]}" bash -c "nice -n 10 flatpak-builder --jobs=$JOBS --disable-rofiles-fuse --force-clean --keep-build-dirs --build-only \
    --state-dir=/work/state /work/build-dir /work/snapmaker-orca-linux/scripts/flatpak/custom-build.yml"
  exit 0
fi

"${RUN[@]}" bash -c "
  set -euo pipefail
  nice -n 10 flatpak-builder --jobs=$JOBS --disable-rofiles-fuse --force-clean --keep-build-dirs --state-dir=/work/state \
    --default-branch=$BRANCH --repo=/work/repo /work/build-dir /work/snapmaker-orca-linux/scripts/flatpak/custom-build.yml
  flatpak build-bundle /work/repo /work/out/trolli-slicer.flatpak io.github.Snapmaker.Snapmaker_Orca $BRANCH
  ls -la /work/out
"
