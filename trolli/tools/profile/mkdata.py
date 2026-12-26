import json,glob,sys,re,collections
sys.setrecursionlimit(9999)
names=[];idx={}
def nid(n):
    if n not in idx: idx[n]=len(names); names.append(n)
    return idx[n]
WIN=re.compile(r'^(wx|_?gtk|_?g_|gdk|_?gio|g_signal|wx.*::|\[lib(gtk|gdk|glib|gobject|wx|gio|pango|cairo|harfbuzz|fontconfig|freetype|X|xcb|gst|soup|pixman)|cairo|pango|FT_|Fc[A-Z]|hb_|start_thread|clone|__clone|\[parallel\]$x)',re.I)
DRV=re.compile(r'gallium|llvmpipe|\bmesa|libLLVM|\[libGL|\[libEGL|\[libdrm|^driCreate|^gl[A-Z]|^_?dri_')
SYS=re.compile(r'^(\[libc|\[libm|\[ld|\[libstdc|\[libgcc|malloc|free$|calloc|realloc|operator (new|delete)|posix_mem|memalign|aligned_alloc|syscall|__sched|sched_yield|__?mem|_?_?str|__?nano|clock_|ppoll|poll$|__poll|read$|write$|fwrite|fread|std::|__cxa|\?$|_int_|cfree|pthread|__pthread|\[vdso|\[kernel|tbb|rml|\[TBB|futex|open|close|rename)')
CAT=[('n',DRV),('w',re.compile(r'^GUI::|^wx|GUI_App|MainFrame|Plater|GLVolume|GLShader|ImGui|ImFont|stbtt|PathLayer|GCodeViewer|GLCanvas|InstanceMesh|BufferTexture|SSWCP|Moonraker|HttpServer|SnapLog|OpenGL|Moonraker|TimeoutMap|WebKit|WebView|JSC|WTF|MediaPlay')),
 ('w',WIN),
 ('f',re.compile(r'3MF|3mf|XML|expat|mz_|tdefl|tinfl|Model::read|ModelObject|ModelVolume|PresetBundle|PresetCollection|Preset::|load_vendor|convex_hull|Qhull|qh_|its_convex|nlohmann|AppConfig|deflate|inflate|png|\[libz|\[libexpat',re.I)),
 ('g',re.compile(r'^GCode|GCodeProcessor|GCodeWriter|SeamPlac|Seam|CoolingBuffer|ExtrusionProcessor|WipeTower|Print::_make_wipe|Print::export|ToolOrdering|LocalZGradient|local_z|clip_extrusion|append_clipped|extrusion_quality|ConflictChecker|PressureEq|FanMover|AvoidCross|Wipe::|OozePrev|SpiralVase|TimeMachine|TimeEstim|PlaceholderParser|LayerResult|write_format|fast_float|extrude|raycast_visib|compute_global_occ')),
 ('s',re.compile(r'PrintObject|^Print::|Layer|Perimeter|Arachne|TreeSupport|Fill|SupportSpots|slice_|slicing|slice|plan_mixed|gradient|Gradient|MixedFil|ColorCore|MultiMaterial|ironing|brim|Brim|skirt|support|Support|export_local_z|BackgroundSlicing|SVG|discover|bridge|Bridge|Flow|infill|surfaces|WallTool|Skeletal')),
 ('l',re.compile(r'Clipper|clipper|offset|union|diff|intersection|boost::|voronoi|Voronoi|AABB|KDTree|Eigen|EdgeGrid|Polyline|Polygon|ExPolygon|expoly|simplify|douglas|its_|TriangleMesh|quick|Point|Line|Geometry|shrink|get_extents|std::',re.I))]
def cat(n):
    if n in ('all','main','CLI::run','exit','thread_proxy','[helper threads]') or n.startswith('std::thread'): return 'y'
    if n=='[graphics driver]': return 'n'
    if n=='[window toolkit]': return 'w'
    if SYS.match(n) or n.startswith('['):
        if DRV.search(n): return 'n'
        if WIN.match(n): return 'w'
        if n.startswith('[parallel'): return 'p'
        return 'y'
    for k,r in CAT:
        if r.search(n): return k
    return 'l'
def norm(n):
    n=re.sub(r'\[abi:cxx11\]','',n); n=re.sub(r'\.(constprop|isra|part|cold)\.?\d*(\.\d+)*','',n)
    n=re.sub(r'\{lambda#(\d+)\}(::operator\(\)?.*)?',r'(part \1)',n)
    if DRV.search(n): return '[graphics driver]'
    if n.startswith('[parallel'): return n
    if WIN.match(n): return '[window toolkit]'
    if re.match(r'\[libc|\[ld|\[libstdc|\[libgcc|\[libm-?',n): return '[system library]'
    if n=='?': return '[not resolved]'
    return n[:110]
SKIP=set()
def conv(t,mn,total):
    """merge equal neighbours down the stack, drop frames under mn"""
    kids=collections.OrderedDict()
    def put(c):
        n=norm(c[0])
        if n in kids: kids[n][1]+=c[1]; kids[n][2].extend(c[2] if len(c)>2 else [])
        else: kids[n]=[n,c[1],list(c[2] if len(c)>2 else [])]
    me=norm(t[0])
    todo=list(t[2] if len(t)>2 else [])
    while todo:
        c=todo.pop(0)
        if norm(c[0])=='[window toolkit]' and len(c)>2 and c[2]:   # pass-through frames of the toolkit: keep only their own part
            rest=c[1]-sum(x[1] for x in c[2])
            todo[:0]=c[2]
            if rest>0 and me!='[window toolkit]': put(['[window toolkit]',rest])
            continue
        if norm(c[0])==me: todo[:0]=(c[2] if len(c)>2 else [])   # same frame again: lift its children
        else: put(c)
    ch=[conv(k,mn,total) for k in kids.values() if k[1]>=mn]
    ch.sort(key=lambda c:-c[1])
    r=[nid(me),round(t[1],1 if total>300 else 2)]
    if ch: r.append(ch)
    return r
def tree(t,frac=.0008): return conv(t,t[1]*frac,t[1])
def drop(t,names_):
    return t
def tl(c,n=160):
    k=max(1,round(len(c)/n)); return [round(sum(c[i:i+k])/len(c[i:i+k]),1) for i in range(0,len(c),k)],k/10
def one(p): return json.load(open(p))
REC=[]
S={'mybenchies':('Four gradient Benchies','Your real plate: U1, three filaments, 925 tool changes'),'fl-bigu1':('Big gradient Benchy with tree supports','U1, 2.5 times size'),'fl-bigtree':('Big one-colour Benchy with tree supports','Vyper, 2.5 times size'),'fl-hipoly':('Ball with 2 million triangles','Very detailed model'),'vy-benchy':('Plain Benchy','Vyper, one colour'),'base':('Six small gradient cubes','U1')}
for k,(t,d) in S.items():
    r=one(f'res/c-{k}.json'); o=dict(id='s-'+k,g='Slicing',t=t,d=d,dur=round(r['dur_ms']/1000,1),v=[])
    o['cores'],o['step']=tl(r['cores'])
    o['v'].append(['Waiting time','s','What the main thread was doing, so this is the time you wait.',tree(r['trees']['wall'])])
    o['v'].append(['CPU work','s','Work of all cores added up.',tree(r['trees']['cpu'])])
    try: h=one(f'res/h-{k}.json')
    except FileNotFoundError: h=None
    if h:
        o['v'].append(['RAM at the peak','MB','What was held in memory at the fullest moment, by the code that asked for it.',tree(h['trees']['peak'])])
        o['v'].append(['Memory turnover','MB','All memory requested during the run, even if it was given back at once.',tree(h['trees']['alloc'])])
    REC.append(o)
g=one('res/g1.json')
def jit(t):   # code made at run time in the window is the shader code of the software graphics card
    if t[0]=='?': t[0]='[libgallium-jit]'
    for c in (t[2] if len(t)>2 else []): jit(c)
for h in g['phases']: jit(h['cpu'])
PH={'start':('Start and open the project','From the click on the icon until the four Benchies are on the plate'),'idle1':('Doing nothing','Window open, project loaded'),'slice':('Slice and show the preview','Click on Slice until the preview is ready'),'idle2':('Doing nothing with the preview','Includes one redraw'),'orbit':('Turn the preview','Dragging the view around'),'device':('Device page','Page opened')}
for h in g['phases']:
    t,d=PH[h['name']]; a=int(h['start']*10); c,st=tl(g['cores'][a:a+int(h['dur']*10)])
    o=dict(id='w-'+h['name'],g='Slicer window',t=t,d=d,dur=round(h['dur'],1),cores=c,step=st,v=[['CPU work','s','Work of all threads added up.',tree(h['cpu'],.0012)]])
    if h.get('heap') and h['heap'][1]>5: o['v'].append(['RAM at the end','MB','What the window holds in memory at the end of this step.',tree(h['heap'],.0008)])
    REC.append(o)
W={'39':('Home page','WebKit web page process'),'232':('Web page process 2','Built at start'),'231':('Web page process 3','Built at start'),'224':('Web page process 4','Built at start')}
for p in sorted(glob.glob('res/g1-*.json')):
    r=one(p); n=re.search(r'\.(\d+)\.json',p).group(1); net='Network' in p
    t,d=('Network helper','WebKit network process') if net else W[n]
    c,st=tl(r['cores']); o=dict(id='p-'+n,g='Helper processes',t=t,d=d,dur=round(r['dur_ms']/1000,1),cores=c,step=st,v=[['CPU work','s','Work of all threads added up, over the whole session of two minutes.',tree(r['trees']['cpu'],.003)]])
    if r['trees'].get('alloc'): o['v'].append(['Memory turnover','MB','All memory requested during the session.',tree(r['trees']['alloc'],.003)])
    REC.append(o)
def incl(t,f):
    n=norm(t[0])
    if f(n): return t[1]
    return sum(incl(c,f) for c in (t[2] if len(t)>2 else []))
MB=one('res/c-mybenchies.json'); BU=one('res/c-fl-bigu1.json'); HM=one('res/h-mybenchies.json'); G1=[h for h in g['phases'] if h['name']=='idle2'][0]['heap']
def inc(t,*fs):
    F=set(fs); return round(incl(t,lambda n:n in F or any(f.endswith('*') and n.startswith(f[:-1]) for f in F)),1)
W1,C1,W2,C2,P1=MB['trees']['wall'],MB['trees']['cpu'],BU['trees']['wall'],BU['trees']['cpu'],HM['trees']['peak']
BL={'load':('Model::read_from_file',),'slice':('slice_volumes_inner',),'plan':('plan_mixed_layers',),'walls':('Layer::make_perimeters',),'prep':('PrintObject::prepare_infill',),'infill':('Layer::make_fills',),'support':('PrintObject::generate_support_material',),'tower':('Print::_make_wipe_tower',),'conflict':('ConflictChecker*',),'seams':('SeamPlacer::init',),'gen':('GCode::process_layer',),'cut':('clip_extrusion_collection_for_local_z',),'cool':('CoolingBuffer*',),'out':('GCodeProcessor::process_buffer',),'layers':('GCode::process_layers',),'rewrite':('GCodeProcessor::run_post_process',),'clipper':('ClipperLib*',),'voronoi':('boost::polygon*','Geometry::VoronoiDiagram*'),'trees':('AABBTreeIndirect*',),'meshcut':('slice_mesh_ex','slice_mesh'),'avoid':('TreeSupport3D::TreeModelVolumes*',),'moves':('GCodeProcessor::store_move_vertex',),'exit':('TimeoutMap::~TimeoutMap',)}
blk={k:dict(w=inc(W1,*f),c=inc(C1,*f),w2=inc(W2,*f),c2=inc(C2,*f),m=inc(P1,*f)) for k,f in BL.items()}
for k,v in blk.items(): print(k,v)
json.dump(dict(blk=blk,names=names,cats=''.join(cat(n) for n in names),rec=REC),open('page/data.json','w'),separators=(',',':'))
import os; print(os.path.getsize('page/data.json'),len(names)); c=collections.Counter(cat(n) for n in names); print(c)
for k in 'lygsfwpn': print(k,[n for n in names if cat(n)==k][:22])
