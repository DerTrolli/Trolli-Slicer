cd ~/lab/build/snapmaker-orca
I=ghcr.io/flathub-infra/flatpak-github-actions:gnome-49; B(){ taskset -c 15 podman run --rm --privileged --network=none -v $PWD:/work $I /work/others/box.sh "$@"; }
mkdir -p others/t/c; B cura bash -c 'cd /; export CURA_ENGINE_SEARCH_PATH=/work/show/set:/app/share/cura/resources/definitions:/app/share/cura/resources/extruders; for k in standard supports strong; do LD_LIBRARY_PATH=/app /app/CuraEngine slice -v -m1 -j /work/show/set/cura-$k.def.json -o /work/others/t/c/$k.gcode -e0 -l /work/show/grid/bunny0.stl -s roofing_layer_count=0 -s flooring_layer_count=0 -s mesh_position_x=100 -s mesh_position_y=100 2>&1 | grep -v "\[debug\]\|\[info\]" | tail -5; done'; ls -la others/t/c; head -12 others/t/c/standard.gcode
for k in standard supports strong; do python3 -c "
import sys; sys.argv=['x','show','a','1','1','^\$']; exec(open('show/grid_run.py').read().split('def run(')[0]); print('$k',gcode('others/t/c/$k.gcode')[:2])"; done
