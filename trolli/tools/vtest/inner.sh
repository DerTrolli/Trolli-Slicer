#!/usr/bin/env bash
# Runs INSIDE the headless cage session (started by start.sh): runs the mock printer and the slicer together
# inside one sandbox without network. Command files dropped into $RUN/cmd/*.sh drive the window; `touch $RUN/quit` ends it.
# Needs a test data folder (DATA) with a printer preset that points at 127.0.0.1:7125.
#   PROJECT=some.3mf ./start.sh     (project files go in ./projects/, which is not committed)
VT="$(cd "$(dirname "$0")" && pwd)"
RUN="$1"; cd "$RUN" || exit 1; mkdir -p cmd out
echo "$DISPLAY" > display.txt
BRANCH="${BRANCH:-trolli}"
DATA="${DATA:-$HOME/.var/app/io.github.Snapmaker.Snapmaker_Orca/cache/orca-vtest-next}"
PROJ="${2:-}"
PDIR="$VT/projects"
setsid flatpak run --branch="$BRANCH" --arch=x86_64 --filesystem="$VT:ro" \
  --nosocket=wayland --nosocket=fallback-x11 --socket=x11 \
  --nosocket=session-bus --nosocket=system-bus --nosocket=pulseaudio --nosocket=ssh-auth \
  --unshare=network --nodevice=dri \
  --unset-env=MESA_LOADER_DRIVER_OVERRIDE --unset-env=__GLX_VENDOR_LIBRARY_NAME \
  --env=LIBGL_ALWAYS_SOFTWARE=1 --env=GALLIUM_DRIVER=llvmpipe \
  --env=WEBKIT_DISABLE_COMPOSITING_MODE=1 --env=WEBKIT_DISABLE_DMABUF_RENDERER=1 --env=WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1 --env=GIO_USE_PROXY_RESOLVER=dummy --env=GIO_USE_NETWORK_MONITOR=base \
  --env=MOCK_RELEASE_TAG="${MOCK_RELEASE_TAG:-v2.4.4}" \
  --command=bash io.github.Snapmaker.Snapmaker_Orca \
  -c 'mkdir -p "$1/mock"; MOCK_DIR="$1/mock" python3 -I "$2" > "$1/mock/server.out" 2>&1 &
      shift 2; exec entrypoint "$@"' _ "$DATA" "$VT/mock_moonraker.py" --datadir "$DATA" ${PROJ:+"$PDIR/$PROJ"} > app.log 2>&1 &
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
