#!/usr/bin/env bash
# usage: start.sh   -> prints the run dir. Headless on purpose: WLR_BACKENDS=headless keeps everything off the user's desktop.
V="$(cd "$(dirname "$0")" && pwd)"; RUN="$V/runs/$(date +%Y%m%d-%H%M%S)"; mkdir -p "$RUN"
cd "$V"
env -u WAYLAND_DISPLAY -u DISPLAY WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1 \
  setsid timeout 3000 cage -d -- bash "$V/${INNER:-inner.sh}" "$RUN" "${PROJECT:-}" > "$RUN/cage.log" 2>&1 < /dev/null &
echo $! > "$RUN/cage.pid"; echo "$RUN"
