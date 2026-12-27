#!/bin/bash
# setup.sh: matched settings for PrusaSlicer and Cura, and the two project variants OrcaSlicer and Bambu Studio need
cd "$(dirname "$0")"; mkdir -p set   # PAT=pattern: only these projects; ONLYPROJ=1: leave the settings of PrusaSlicer and Cura alone
if [ -z "$ONLYPROJ" ]; then
P='layer_height = 0.2
first_layer_height = 0.25
nozzle_diameter = 0.4
filament_diameter = 1.75
filament_density = 1.32
extrusion_multiplier = 0.98
extrusion_width = 0.42
external_perimeter_extrusion_width = 0.42
perimeter_extrusion_width = 0.45
infill_extrusion_width = 0.45
solid_infill_extrusion_width = 0.42
top_infill_extrusion_width = 0.42
first_layer_extrusion_width = 0.5
support_material_extrusion_width = 0.42
perimeters = 2
top_solid_layers = 5
top_solid_min_thickness = 1
bottom_solid_layers = 3
bottom_solid_min_thickness = 0
fill_density = 15%
fill_pattern = grid
top_fill_pattern = monotoniclines
bottom_fill_pattern = monotonic
perimeter_generator = classic
external_perimeters_first = 0
infill_overlap = 15%
skirts = 0
brim_width = 0
elefant_foot_compensation = 0.15
resolution = 0.012
gcode_resolution = 0.012
seam_position = aligned
bed_shape = 0.5x1,270.5x1,270.5x271,0.5x271
max_print_height = 270
gcode_flavor = klipper
use_relative_e_distances = 1
layer_gcode = 
start_gcode = 
before_layer_gcode = ;BEFORE\nG92 E0
arc_fitting = disabled
thumbnails = 
solid_infill_below_area = 15
perimeter_speed = 300
external_perimeter_speed = 200
infill_speed = 270
solid_infill_speed = 250
top_solid_infill_speed = 200
travel_speed = 500'
echo "$P" > set/prusa-standard.ini
(echo "$P"; echo 'support_material = 1
support_material_auto = 1
support_material_style = organic
support_material_threshold = 30
support_material_interface_layers = 2
support_material_bottom_interface_layers = 2
support_material_contact_distance = 0.2') > set/prusa-supports.ini
echo "$P" | sed 's/^layer_height.*/layer_height = 0.12/;s/^perimeters =.*/perimeters = 4/;s/^fill_density.*/fill_density = 30%/;s/^fill_pattern.*/fill_pattern = gyroid/' > set/prusa-strong.ini
C="layer_height=0.2 layer_height_0=0.25 machine_nozzle_size=0.4 line_width=0.42 wall_line_width_0=0.42 wall_line_width_x=0.45 infill_line_width=0.45 skin_line_width=0.42 initial_layer_line_width_factor=119 wall_line_count=2 top_layers=5 bottom_layers=3 infill_pattern=grid infill_sparse_density=15 infill_overlap=15 adhesion_type=none material_diameter=1.75 material_flow=98 xy_offset_layer_0=-0.15 machine_width=271 machine_depth=272 machine_height=270 machine_center_is_zero=false relative_extrusion=true meshfix_maximum_resolution=0.05 meshfix_maximum_deviation=0.012 speed_print=250 speed_wall_0=200 speed_wall_x=300 speed_travel=500 roofing_layer_count=0 z_seam_type=sharpest_corner prime_blob_enable=false machine_gcode_flavor=Marlin machine_start_gcode= machine_end_gcode= center_object=false"
box(){ podman run --rm --privileged --network=none -v $PWD/..:/work ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 /work/others/box.sh cura "$@"; }
for k in standard supports strong; do X="$C"; [ $k = supports ] && X="$C support_enable=true support_structure=tree support_type=everywhere support_angle=60"; [ $k = strong ] && X="${C/layer_height=0.2 /layer_height=0.12 } wall_line_count=4 infill_sparse_density=30 infill_pattern=gyroid"
 box python3 /work/show/curaset.py /app/share/cura/resources/definitions /work/show/set/cura-$k.json $X
 python3 -I - $k <<'Y'
import json,sys
k=sys.argv[1]; v=json.load(open('set/cura-%s.json'%k)); b=json.load(open('../others/cura/app/share/cura/resources/definitions/fdmprinter.def.json')); e=json.load(open('../others/cura/app/share/cura/resources/definitions/fdmextruder.def.json'))
def w(c):
    for n,s in c.items():
        if n in v and s.get('type')!='category': s['default_value']=v[n]; s.pop('value',None)
        w(s.get('children',{}))
w(b['settings']); w(e['settings']); b['metadata']['machine_extruder_trains']={'0':'cura-extruder-%s'%k}; json.dump(b,open('set/cura-%s.def.json'%k,'w')); json.dump(e,open('set/cura-extruder-%s.def.json'%k,'w'))
Y
done
fi
python3 -I - <<'Y'
import zipfile,json,glob,os
P=os.environ.get('PAT','g-*-*-*')
for f in glob.glob('grid/%s.3mf'%P):
    if f.count('.')>1: continue
    z=zipfile.ZipFile(f)
    if json.loads(z.read('Metadata/project_settings.config'))['support_style']!='organic' and 'supports' in f:   # the same kind of tree supports in every slicer
        with zipfile.ZipFile(f+'.tmp','w',zipfile.ZIP_DEFLATED,compresslevel=1) as o:
            for i in z.infolist():
                d=z.read(i)
                if i.filename=='Metadata/project_settings.config': c=json.loads(d); c['support_style']='organic'; d=json.dumps(c,indent=1)
                o.writestr(i.filename,d)
        os.replace(f+'.tmp',f); z=zipfile.ZipFile(f)
    for s in ('orca','bambu'):
        with zipfile.ZipFile(f[:-4]+'.%s.3mf'%s,'w',zipfile.ZIP_DEFLATED,compresslevel=1) as o:
            for i in z.infolist():
                d=z.read(i)
                if i.filename=='Metadata/project_settings.config':
                    c=json.loads(d); c['raft_first_layer_expansion']='0'; c['nozzle_volume_type']=['Standard']*len(c['nozzle_volume_type'])
                    for k in c:   # Snapmaker's own start and end code uses words only its slicer knows; it is a few lines and plays no role for the time
                        if k.endswith('_gcode') and k!='layer_change_gcode': c[k]=[';']*len(c[k]) if isinstance(c[k],list) else ('G28' if k=='machine_start_gcode' else 'T[next_extruder]' if k=='change_filament_gcode' else ';')
                    if s=='bambu': c['skin_infill_line_width']=c['skeleton_infill_line_width']=c['sparse_infill_line_width']
                    if s=='bambu' and c['enable_support']=='1': c['support_style']='tree_organic'
                    d=json.dumps(c,indent=1)
                if i.filename=='3D/3dmodel.model' and s=='bambu': d=d.replace(b'Snapmaker_Orca-2.4.3',b'BambuStudio-02.09.02.65').replace(b'Snapmaker_Orca:3mfVersion',b'BambuStudio:3mfVersion')
                if i.filename=='3D/3dmodel.model' and s=='orca': d=d.replace(b'Snapmaker_Orca-2.4.3',b'OrcaSlicer-2.5.5').replace(b'Snapmaker_Orca:3mfVersion',b'BambuStudio:3mfVersion')
                o.writestr(i.filename,d)
Y
ls grid | wc -l; echo SETUPDONE
