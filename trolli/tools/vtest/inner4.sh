#!/usr/bin/env bash
# inner4.sh: like inner3.sh, but with the real graphics settings of the app (no WEBKIT_* switches, graphics card) and a replay of the printer's Fluidd page.
# ENTRY = start script to test (default: the one in the package)
# Runs INSIDE the headless cage session (started by start.sh with INNER=inner3.sh).
# Like inner2.sh, but: uses a copy of the test settings folder prepared for the new build (printer preset pointing at the mock printer),
# runs the mock printer (mock_moonraker.py) INSIDE the same network-less sandbox before the slicer starts, and takes the flatpak branch from $BRANCH.
#   BRANCH=custom-next PROJECT=gradient-test.3mf INNER=inner3.sh ./start.sh
RUN="$1"; cd "$RUN" || exit 1; mkdir -p cmd out
echo "$DISPLAY" > display.txt
BRANCH="${BRANCH:-trolli}"
DATA="${DATA:-$HOME/.var/app/io.github.Snapmaker.Snapmaker_Orca/cache/orca-vtest-next}"
PROJ="${2:-}"
VT="${VT:-$HOME/orca-vtest}" # folder with start.sh, projects/, rec/ and site/
PDIR="$VT/projects"
setsid flatpak run --branch="$BRANCH" --arch=x86_64 --filesystem="$VT:ro" \
  --nosocket=wayland --nosocket=fallback-x11 --socket=x11 \
  --nosocket=session-bus --nosocket=system-bus --nosocket=pulseaudio --nosocket=ssh-auth \
  --unshare=network \
  --env=WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1 --env=GIO_USE_PROXY_RESOLVER=dummy --env=GIO_USE_NETWORK_MONITOR=base \
  --env=MOCK_RELEASE_TAG="${MOCK_RELEASE_TAG:-v2.4.4}" \
  --command=bash io.github.Snapmaker.Snapmaker_Orca \
  -c 'mkdir -p "$1/mock"; MOCK_DIR="$1/mock" python3 -I "$2/mockws.py" "$2/rec/rec.json" "$2/site" > "$1/mock/server.out" 2>&1 &
      E="$3"; shift 3; exec "$E" "$@"' _ "$DATA" "$VT/fluidd-mock" "${ENTRY:-entrypoint}" --datadir "$DATA" ${PROJ:+"$PDIR/$PROJ"} > app.log 2>&1 &
echo $! > app.pid
while [ ! -e quit ]; do
  for f in cmd/*.sh; do
    [ -e "$f" ] || continue
    b=$(basename "$f" .sh)
    timeout 170 bash "$f" > "out/$b.out" 2>&1; echo "rc=$?" >> "out/$b.out"
    mv "$f" "cmd/$b.done"
  done
  sleep 0.4
done
kill -- -"$(cat app.pid)" 2>/dev/null; sleep 2; echo finished > finished.txt
