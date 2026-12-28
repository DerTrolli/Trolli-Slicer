#!/bin/bash
# rig.sh, in the container: virtual screen, mock printer and slicer; runs /g/cmd/*.sh one after the other until /g/quit
# APPD = finished build, DATA = settings folder, FILE = project (optional)
cd /g; rm -rf cmd out quit; mkdir -p cmd out mock; export DISPLAY=:9 HOME=/tmp/home; mkdir -p $HOME
Xvfb :9 -screen 0 1600x1000x24 +extension GLX +extension XTEST -nolisten tcp -ac > xvfb.log 2>&1 &
sleep 2; rm -f /g/bus; dbus-daemon --session --address=unix:path=/g/bus --fork --print-pid
MOCK_DIR=/g/mock MOCK_API_PORT=7125 MOCK_WEB_PORT=80 python3 -I /g/mock_moonraker.py > mock.log 2>&1 &
cat > fb <<'X'
#!/bin/bash
exec flatpak build --bind-mount=/usr/bin/flatpak-spawn=/g/spawn --share=network --share=ipc --socket=x11 --filesystem=/g --filesystem=/tmp/.X11-unix --env=DISPLAY=:9 --env=HOME=/tmp/home --env=LC_ALL=C.UTF-8 --env=LIBGL_ALWAYS_SOFTWARE=1 --env=GSK_RENDERER=cairo --env=WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1 --env=WEBKIT_DISABLE_DMABUF_RENDERER=1 --env=GIO_USE_NETWORK_MONITOR=base --env=GTK_A11Y=none --env=DBUS_SESSION_BUS_ADDRESS=unix:path=/g/bus /app-build "$@"
X
chmod +x fb spawn
./fb ${ENTRY:-/app/bin/snapmaker-orca} --datadir /g/data ${FILE:+"$FILE"} > app.log 2>&1 &
echo $! > app.pid
shot(){ ffmpeg -loglevel error -y -f x11grab -video_size 1600x1000 -i :9 -frames:v 1 /g/out/$1.png; }
xt(){ ./fb python3 /g/xt.py "$@"; }
while [ ! -e quit ]; do for f in cmd/*.sh; do [ -e "$f" ] || { sleep .3; continue; }; n=$(basename $f .sh); . ./$f > out/$n.txt 2>&1; mv $f out/$n.done; done; done
