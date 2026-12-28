# copies of test projects with changed settings: zshift-<name>.3mf
import json, re, zipfile, os
P = os.path.expanduser("~/lab/build/snapmaker-orca/slicetest/proj/")
Z = {"zaa_enabled": "1", "zaa_min_z": "0.05", "zaa_minimize_perimeter_height": "35"}
TWO = {"support_interface_filament": "2", "support_filament": "1"}
JOBS = {  # name: source, settings, filament of the objects
    "benchy": ("speed-treeone", {**Z, **TWO}, "1"),
    "benchyoff": ("speed-treeone", {**TWO, "zaa_enabled": "0"}, "1"),
    "four": ("mybenchies", Z, "1"),
    "all": ("zshift-shapes-classic", {**Z, "retract_after_outer_wall": "1", "top_surface_expansion": "1", "top_surface_expansion_margin": "1", "seam_embedded_headroom": "10",
                                       "enable_prime_tower": "1", "color_core": "1", "color_core_filament": "2", "color_face_layers": "3", "enable_support": "1", "small_support_perimeter_speed": "30"}, None),
    "iio": ("zshift-shapes-arachne", {**Z, "wall_sequence": "inner-outer-inner wall", "wall_loops": "3"}, None),
    "inffirst": ("zshift-shapes-classic", {**Z, "is_infill_first": "1"}, None),
    "varlay": ("zshift-shapes-classic", {**Z, "layer_height": "0.12", "reduce_crossing_wall": "1"}, None),
    "byobj": ("mybenchies", {**Z, "print_sequence": "by object", "enable_prime_tower": "0"}, "1"),
}
for name, (source, extra, filament) in JOBS.items():
    a = zipfile.ZipFile(P + source + ".3mf"); b = zipfile.ZipFile(P + "zshift-" + name + ".3mf", "w", zipfile.ZIP_DEFLATED)
    for n in a.namelist():
        d = a.read(n)
        if n == "Metadata/project_settings.config":
            c = json.loads(d)
            for k, v in extra.items():
                c[k] = [v] * len(c[k]) if isinstance(c.get(k), list) else v
            s = c["different_settings_to_system"]
            s[0] = ";".join(sorted(set(filter(None, s[0].split(";"))) | set(extra)))
            d = json.dumps(c, indent=1).encode()
        elif n == "Metadata/model_settings.config" and filament:
            d = re.sub(rb'key="extruder" value="[^"]*"', b'key="extruder" value="' + filament.encode() + b'"', d)
        b.writestr(n, d)
    b.close(); print(name)
