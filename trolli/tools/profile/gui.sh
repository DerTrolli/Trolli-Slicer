#!/bin/bash
# gui.sh <tag> <project in check/gui> <heap mean|0>: window under the recorder on the invisible screen of the server
B=$HOME/lab/build/snapmaker-orca; cd $B; G=check/gui-fl; t=$1; mkdir -p $G flame/out/$t
for f in rig.sh spawn mock_moonraker.py xt.py; do cp check/gui-050/$f $G/; done
rm -rf $G/data; cp -a check/gui-050/data-u1 $G/data; cp check/gui/$2 $G/p.3mf
sed -i "s#exec flatpak build #exec flatpak build \$PENV #; s#^./fb \${ENTRY#mark start; PENV=\"--env=LD_PRELOAD=/work/flame/prof2.so --env=PROF_OUT=/work/flame/out/$t --env=PROF_CPU=10 --env=PROF_HEAP=$3 --env=PROF_ONLY=snapmaker-orcaWebKitWebProcessWebKitNetworkProcess\" ./fb \${ENTRY#" $G/rig.sh
sed -i "s#^shot()#mark(){ python3 -c 'import time,sys; print(sys.argv[1],time.monotonic())' \$1 >> /work/flame/out/$t/marks; }\nsnap(){ for p in \$(pgrep -f 'snapmaker-orca --datadir|WebKit(Web|Network)Process'); do c=\$(cat /proc/\$p/comm); case \$c in bash|bwrap|flatpak*) continue;; esac; cat /proc/\$p/smaps > /work/flame/out/$t/smaps.\$1.\$c.\$p; done; }\nshot()#" $G/rig.sh
# functions must stand before the program starts
python3 -I - $G/rig.sh <<'P'
import sys
p=sys.argv[1]; L=open(p).read().split('\n'); f=[l for l in L if l.startswith(('mark()','snap()'))]; L=[l for l in L if l not in f]; L[2:2]=f; open(p,'w').write('\n'.join(L))
P
rm -f flame/out/$t/marks $G/quit
podman run -d --rm --name flame-gui --privileged --network=none --memory=14g --memory-swap=14g -e FILE=/g/p.3mf -v $PWD/$G:/g -v $PWD:/work -v $PWD/build-dir:/app-build:ro ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 taskset -c 0-7 bash /g/rig.sh
