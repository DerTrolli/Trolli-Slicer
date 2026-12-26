import json,re,collections,sys
sys.setrecursionlimit(9999)
G=[('Stand-in for the graphics card',r'gallium|llvmpipe|\[libGL|driCreate'),
('List of all moves',r'store_move_vertex'),('Tables for the preview',r'PathLayer|GCodeViewer|PathRenderer|load_gcode_preview'),
('Line list for rewriting the file',r'run_post_process'),('Models in the 3D view',r'GLVolume|reload_scene|AABBMesh|GLModel'),
('Loaded models',r'_BBS_3MF|ModelVolume|ModelObject|Model::'),('Fonts and icons',r'ImGui|ImFont|BitmapCache|load_from_svg|gdk_pixbuf|GLTexture'),
('Presets, twice',r'Preset'),('Slicing data',r'Print::|PrintObject|GCode'),('Main window and pages',r'MainFrame|Plater|Panel|Dialog')]
def grp(h):
    c=collections.Counter()
    def go(t,path):
        ch=t[2] if len(t)>2 else []; s=t[1]-sum(x[1] for x in ch); p=path+' ; '+t[0]
        if s>0: c[next((n for n,r in G if re.search(r,p)),'Everything else')]+=s
        for x in ch: go(x,p)
    go(h,''); return c
g=json.load(open('res/g1.json')); o={}
for h in g['phases']:
    if h['name'] in('idle1','idle2'): c=grp(h['heap']); o[h['name']]=c; print(h['name'],round(sum(c.values())),[(k,round(v)) for k,v in c.most_common()])
for f in('mybenchies','fl-bigu1','fl-hipoly'):
    r=json.load(open(f'res/h-{f}.json')); c=grp(r['trees']['peak']); print(f,round(r['heap_peak_mb']),r['heap_peak_t'],[(k,round(v)) for k,v in c.most_common()])
json.dump(o,open('ramgrp.json','w'))
