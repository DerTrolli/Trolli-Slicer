#!/usr/bin/env python3
"""Writes Bambu Lab's filaments as presets for the Snapmaker U1 into trolli/profiles.

What depends on the printer (bed, retraction, tool change, fan, pressure advance, nozzle limits) comes from the U1
preset of a similar filament in Snapmaker's profiles; what depends on the filament (temperature, flow, density,
price, top speed) comes from Bambu Lab's presets (bambu_values.json), its colours from bambu_colours.json.
Run it again after updating submodules/Profiles:
    python3 trolli/profiles/make_bambu.py
cmake/SyncSnapmakerProfiles.cmake adds the result to Snapmaker's presets on every build. Raise the number in
revision.txt with every change: installed copies are only replaced by a higher number.
Left out: PPS-CF (320 C, the U1 ends at 300), TPU 75A (2.85 mm), and Support W, Support G and PA-CF (no longer sold).
"""
import json, os
HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(os.environ.get('PROFILES', os.path.join(HERE, '..', '..', 'submodules', 'Profiles')), 'Snapmaker', 'filament')
OUT = os.path.join(HERE, 'filament')
# U1 preset that a Bambu filament is based on, in the order of the list in the slicer
KINDS = {
    'PLA Matte': 'Snapmaker PLA Matte', 'PLA Basic': 'Snapmaker PLA Basic', 'PETG HF': 'Snapmaker PETG HF', 'PLA Silk+': 'Snapmaker PLA Silk',
    'PLA Silk': 'Snapmaker PLA Silk', 'PLA Translucent': 'Snapmaker PLA Translucent', 'PLA Tough+': 'Snapmaker PLA Basic', 'PLA Tough': 'Snapmaker PLA Basic',
    'PLA Lite': 'Snapmaker PLA Basic', 'PLA Pure': 'Snapmaker PLA Basic', 'PLA Palette': 'Snapmaker PLA Basic', 'PLA Metal': 'Snapmaker PLA Basic',
    'PLA Galaxy': 'Snapmaker PLA Basic', 'PLA Sparkle': 'Snapmaker PLA Starlight', 'PLA Marble': 'Snapmaker PLA Marble', 'PLA Glow': 'Snapmaker PLA Glow',
    'PLA Wood': 'Snapmaker PLA Wood', 'PLA Dynamic': 'Snapmaker PLA Basic', 'PLA Aero': 'Generic PLA', 'PLA-CF': 'Snapmaker PLA-CF',
    'PETG Basic': 'Snapmaker PETG', 'PETG Matte': 'Snapmaker PETG', 'PETG Translucent': 'Snapmaker PETG Translucent', 'PETG-CF': 'Snapmaker PETG-CF',
    'ABS': 'Snapmaker ABS', 'ABS-GF': 'Snapmaker ABS', 'ASA': 'Snapmaker ASA', 'ASA-Aero': 'Snapmaker ASA', 'ASA-CF': 'Snapmaker ASA',
    'PC': 'Generic PC', 'PC FR': 'Generic PC', 'TPU 95A HF': 'Snapmaker TPU 95A HF', 'TPU 95A': 'Snapmaker TPU 95A HF', 'TPU for AMS': 'Snapmaker TPU 95A HF',
    'TPU 90A': 'Snapmaker TPU 90A', 'TPU 85A': 'Snapmaker TPU 90A', 'PAHT-CF': 'Generic PA-CF', 'PA6-CF': 'Generic PA-CF', 'PA6-GF': 'Generic PA-CF',
    'PPA-CF': 'Generic PA-CF', 'PET-CF': 'Generic PA-CF', 'Support For PLA': 'Snapmaker Support For PLA', 'Support For PLA/PETG': 'Snapmaker Support For PLA',
    'Support For PA/PET': 'Generic PA', 'Support for ABS': 'Snapmaker ABS', 'PVA': 'Snapmaker PVA',
}
TYPES = {'ABS-GF': 'ABS-GF', 'ASA-Aero': 'ASA-Aero', 'PLA Aero': 'PLA-AERO', 'PA6-CF': 'PA6-CF', 'PA6-GF': 'PA-GF', 'PPA-CF': 'PPA-CF', 'PET-CF': 'PET-CF'}
def load(path):
    with open(path, encoding='utf-8') as f: return json.load(f)
def write(name, data, indent=2):
    with open(os.path.join(HERE, name), 'w', encoding='utf-8') as f: json.dump(data, f, indent=indent, ensure_ascii=False); f.write('\n')
values = load(os.path.join(HERE, 'bambu_values.json'))['presets']
colours = load(os.path.join(HERE, 'bambu_colours.json'))['colours']
os.makedirs(OUT, exist_ok=True)
entries, library, written = [], [], set()
def save(d):
    file = d['name'].replace('/', '-') + '.json'
    write(os.path.join('filament', file), d, 4)
    written.add(file); entries.append({'name': d['name'], 'sub_path': 'filament/' + file})
for kind, base in KINDS.items():
    name = 'Bambu ' + kind
    v = values[name]
    temp, first = int(v['nozzle_temperature']), max(int(v['nozzle_temperature_initial_layer']), int(v['nozzle_temperature']))
    assert first <= 300, name
    def adapt(d):
        both = lambda key, value: [value] * max(len(d.get(key) or []), 1)   # second value: high flow nozzle
        d.pop('renamed_from', None)
        d.update(filament_vendor=['Bambu Lab'], filament_density=[v['filament_density']], filament_cost=[v['filament_cost']], filament_settings_id=[''],
                 filament_flow_ratio=both('filament_flow_ratio', v['filament_flow_ratio']), nozzle_temperature=both('nozzle_temperature', str(temp)),
                 nozzle_temperature_initial_layer=both('nozzle_temperature_initial_layer', str(first)),
                 nozzle_temperature_range_low=[v['nozzle_temperature_range_low']], nozzle_temperature_range_high=[str(min(300, int(v['nozzle_temperature_range_high'])))],
                 temperature_vitrification=[v['temperature_vitrification']], required_nozzle_HRC=[v['required_nozzle_HRC']],
                 filament_soluble=[v['filament_soluble']], filament_is_support=[v['filament_is_support']])
        if kind in TYPES: d['filament_type'] = [TYPES[kind]]
        # never faster than either maker says
        if d.get('filament_max_volumetric_speed'):
            d['filament_max_volumetric_speed'] = ['%g' % min(float(s), float(v['filament_max_volumetric_speed'])) for s in d['filament_max_volumetric_speed']]
        return d
    b = adapt(load(os.path.join(SRC, base + ' @U1 base.json')))
    b.setdefault('filament_max_volumetric_speed', [v['filament_max_volumetric_speed']])
    b.update(name=name + ' @U1 base', filament_id=v['filament_id'])
    save(b)
    nozzles = 0
    for i, nozzle in enumerate(('0.2', '0.4', '0.6', '0.8')):
        path = os.path.join(SRC, f'{base} @U1 {nozzle} nozzle.json')
        if not os.path.exists(path): continue
        d = adapt(load(path)); nozzles += 1
        assert d['inherits'] == base + ' @U1 base', path
        d.update(name=f'{name} @U1 {nozzle} nozzle', inherits=name + ' @U1 base', setting_id=f"TROLLI{v['filament_id'][2:]}{i + 1}")
        d.pop('filament_id', None)
        save(d)
    assert nozzles, name
    items = []
    for e in colours:
        if e['id'] != v['filament_id']: continue
        # "#00000000" is Bambu Lab's code for clear plastic; more than two parts can only be shown as a gradient
        shown = ['#FFFFFF' if c.upper() == '#00000000' else c[:7].upper() for c in e['colours']]
        names = {{'zh': 'zh_CN'}.get(k, k): n for k, n in e['names'].items()}
        items.append({'sku': 'BBL-' + e['code'], 'mode': int(e['type'] == 'gradient' or len(shown) > 2), 'filament_color': shown, 'color_name': names, 'enabled': True})
    if items: library.append({'filament_id': v['filament_id'], 'filament_name': name + ' @U1', 'filament_type': kind, 'enabled': True, 'filament_color': items})
for old in set(os.listdir(OUT)) - written: print('no longer needed:', old)
write('filament_list.json', entries)
write('filaments_colours.json', library, 1)
write('filament_order.json', list(KINDS))
print(len(KINDS), 'filaments,', len(entries), 'presets,', sum(len(f['filament_color']) for f in library), 'colours of', len(library), 'filaments')
