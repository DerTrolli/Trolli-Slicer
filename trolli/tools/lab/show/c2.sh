cd ~/lab/build/snapmaker-orca; D=others/cura/app/share/cura/resources/definitions
grep -o '"roofing_layer_count"\|"flooring_layer_count"\|"roofing_[a-z_]*count"' $D/fdmprinter.def.json $D/fdmextruder.def.json | sort | uniq -c; grep -c roofing_layer_count show/set/cura-standard.def.json
sed -i 's#/work/show/grid/bunny0.stl -s#/work/show/grid/bunny0.stl -s roofing_layer_count=0 -s flooring_layer_count=0 -s#; s#tail -5#grep -v "\\[debug\\]\\|\\[info\\]" | tail -5#' show/c.sh; bash show/c.sh
