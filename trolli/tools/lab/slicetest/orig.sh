cd ~/lab/build/snapmaker-orca
T="q-s1 q-s10 q-s100 t-size-1 t-size-4 t-sizes-mix t-mech-plate t-mech-helical t-mech-lattice t-mech-gears9 t-mech-tower t-sup-bunny-grid t-sup-bunny-organic t-sup-bunny-strong t-detail-ball t-wall-classic t-wall-arachne t-fill-gyroid t-fill-cubic t-layer-0.12 t-multi-stripes t-vyper-benchy"
VERS="original=slicetest/stock,0.5.2pkg=build-dir" python3 bench/bench.py bench "$T" 2; echo ORIGDONE
