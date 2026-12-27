# plates.py <proj folder> <models folder> <stock app folder>: writes the test plates of the showcase series and tests.json.
# Base: the official profile "0.20mm Standard @Snapmaker U1", not a personal one. Uses the model code of ../bench/make.py.
import sys,os,json,glob,re,math
HERE=os.path.dirname(os.path.abspath(__file__)); PROJ,MODELS,STOCK=sys.argv[1:4]; OPT=json.load(open(HERE+'/options.json'))
src=open(HERE+'/make.py').read(); src=src[:src.index("ONLY=set(sys.argv[3]")]
exec(compile(src,'make.py','exec'))
ONLY=None; EXTRA={}
def load(k):
    d={}
    for f in glob.glob(STOCK+'/files/share/Snapmaker_Orca/profiles/Snapmaker/'+k+'/**/*.json',recursive=True):
        j=json.load(open(f,encoding='utf-8-sig')); d[j['name']]=j
    return d
def res(fs,n): j=fs[n]; b=dict(res(fs,j['inherits'])) if j.get('inherits') else {}; b.update(j); return b
C=U1['conf']; std=res(load('process'),'0.20mm Standard @Snapmaker U1 (0.4 nozzle)')
for k,v in std.items():
    if k in C and k not in ('name','from','type','version'):
        C[k]=v if isinstance(v,list) or not isinstance(C[k],list) else [v]*len(C[k])
C['print_settings_id']='0.20mm Standard @Snapmaker U1 (0.4 nozzle)'; C['mixed_filament_definitions']=''; C['different_settings_to_system']=['']*len(C['different_settings_to_system'])
BED=C['printable_area']
# ---- more meshes
def sub(m):   # every triangle into four, same shape
    v,t=list(m[0]),[]; ix={}
    def mid(a,b):
        k=(a,b) if a<b else (b,a)
        if k not in ix: ix[k]=len(v); v.append(tuple((v[a][i]+v[b][i])/2 for i in range(3)))
        return ix[k]
    for a,b,c in m[1]: x,y,z=mid(a,b),mid(b,c),mid(c,a); t+=[(a,x,z),(x,b,y),(z,y,c),(x,y,z)]
    return v,t
def ripple(n):   # a ball of 60 mm with waves in two directions; about n triangles, all of them real detail
    b=max(8,int(math.sqrt(n/4))); a=2*b; v=[(0,0,-30.)]; t=[]
    for i in range(1,b):
        p=math.pi*i/b; 
        for j in range(a): w=2*math.pi*j/a; r=30+.8*math.sin(9*w)*math.sin(p)*math.sin(7*p); v.append((r*math.sin(p)*math.cos(w),r*math.sin(p)*math.sin(w),-30*math.cos(p)))
    v.append((0,0,30.)); T_=len(v)-1; I=lambda i,j:1+(i-1)*a+j%a
    for j in range(a):
        t.append((0,I(1,j+1),I(1,j))); t.append((T_,I(b-1,j),I(b-1,j+1)))
        for i in range(1,b-1): t+=[(I(i,j),I(i,j+1),I(i+1,j+1)),(I(i,j),I(i+1,j+1),I(i+1,j))]
    return v,t
old=mesh
def mesh(n):
    if n in M: return M[n]
    if '*' in n: b,k=n.split('*'); m=old(b); [m:=sub(m) for _ in range(int(k))]; M[n]=m
    elif n.startswith('ripple-'): M[n]=ripple(int(n[7:]))
    elif n.startswith('plate-'): M[n]=plate(int(n[6:]),6,2,12)
    elif '#' in n: M[n]=old(n.split('#')[0])   # same model as its own file
    else: return old(n)
    return M[n]
_make=make
def mk(name,group,objs,cfg={},x=None,y=None,real=True,**k):
    n=len(T); _make(name,group,objs,cfg,**k); T[n].update(x=x,series=y)
ob5=lambda k=5,**q:[ob('benchy',**q) for _ in range(k)]
D=(0,0,1); NT={'enable_prime_tower':'0'}
TR={'enable_support':'1','support_type':'tree(auto)','support_style':'default'}; NO={'enable_support':'1','support_type':'normal(auto)','support_style':'grid'}
# ---- A. what costs time: one thing changed at a time, everything else fixed
for k in (0,1,2): mk('a-tri-same-%d'%k,'More triangles, same shape',[ob('benchy*%d'%k if k else 'benchy')],x=225154*4**k,y='tri-same')
for n in (20000,100000,500000,1000000,2000000,4000000): mk('a-tri-detail-%d'%n,'More triangles, real detail',[ob('ripple-%d'%n)],x=len(mesh('ripple-%d'%n)[1]),y='tri-detail')
for s in (.5,1,1.5,2,3,4): mk('a-size-%g'%s,'Model size',[ob('benchy',s=s)],x=s*100,y='size')
for h in ('0.08','0.12','0.16','0.2','0.24','0.28'): mk('a-layer-'+h,'Layer height',[ob('benchy',s=1.5)],{'layer_height':h},x=float(h),y='layer')
for n in (1,2,5,10,25,50,100): mk('a-copies-%d'%n,'Equal copies',ob5(n),x=n,y='copies')
for n in (1,2,5,10,25): mk('a-files-%d'%n,'Same model from separate files',[ob('benchy#%d'%i) for i in range(n)],x=n,y='files')
for n in (2,5,10,25): mk('a-scaled-%d'%n,'Copies, each another size',[ob('benchy',s=.8+.4*i/(n-1)) for i in range(n)],x=n,y='scaled')
for n in (2,5,10,25): mk('a-turned-%d'%n,'Copies, each turned',[ob('benchy',z=180*i/n) for i in range(n)],x=n,y='turned')
for n in (4,8,12,16,20): mk('a-holes-%d'%n,'Holes in a plate',[ob('plate-%d'%n)],x=n*n,y='holes')
for n in (4,8,12,16,20): mk('a-holesar-%d'%n,'Holes in a plate, Arachne',[ob('plate-%d'%n)],{'wall_generator':'arachne'},x=n*n,y='holesar')
for q in (0,5,10,15,25,40,60,80,100): mk('a-fill-%d'%q,'Infill density',[ob('bunny')],{'sparse_infill_density':'%d%%'%q,**({'sparse_infill_pattern':'zigzag'} if q==100 else {})},x=q,y='fill')
for q in (1,2,3,4,6,8,10): mk('a-walls-%d'%q,'Number of walls',[ob('ksr',s=1.5)],{'wall_loops':str(q)},x=q,y='walls')
for q in (1,2,3): mk('a-colors-%d'%q,'Colours side by side',[ob('voron',ext=1+i%q) for i in range(6)],x=q,y='colors')
for q in (1,4,9,16,36): mk('a-gears-%d'%q,'Small gears',[ob('gear',s=.5) for i in range(q)],x=q,y='gears')
# ---- B. difficult projects of the big series with the official profile (without the gradient ones: the original has no gradients)
N0=len(T); lst=open(HERE+'/list.py').read(); real=_make
def make(name,group,objs,cfg={},b=U1,**k):
    if any(p['ext']==4 for o in objs for p in o['parts']) or name in ('t-detail-ball2','t-multi-byobject'): return
    real(name,group,objs,cfg,b=b,**k)
exec(compile(lst,'list.py','exec'))
make=real
# ---- C. every print setting, one at a time, five Benchies
CTX={'plain':(ob5(),{}),'support':(ob5(x=35),NO),'tree':(ob5(x=35),{**TR,'support_style':'tree_hybrid'}),'organic':(ob5(x=35),{**TR,'support_style':'organic'}),
 'two colours':([ob('benchy',ext=1+i%2) for i in range(5)],{'enable_prime_tower':'1'}),'painted':([ob('benchy',paint='stripes') for i in range(2)],{'enable_prime_tower':'1'}),
 'ironing':(ob5(),{'ironing_type':'top'}),'fuzzy':(ob5(),{'fuzzy_skin':'external','fuzzy_skin_noise_type':'perlin'}),'arachne':(ob5(),{'wall_generator':'arachne'}),'scarf':(ob5(),{'seam_slope_type':'all'}),
 'vase':(ob5(1),{'spiral_mode':'1','wall_loops':'1','top_shell_layers':'0','sparse_infill_density':'0%',**NT}),'lockedzag':(ob5(),{'sparse_infill_pattern':'lockedzag'}),'lattice':(ob5(),{'sparse_infill_pattern':'lateral-lattice'}),
 'crosszag':(ob5(),{'sparse_infill_pattern':'crosszag'}),'brim':(ob5(),{'brim_type':'outer_only','brim_width':'5'}),'ears':(ob5(),{'brim_type':'brim_ears','brim_width':'5'}),'skirt':(ob5(),{'skirt_loops':'2','skirt_height':'5'}),
 'polyholes':(ob5(),{'hole_to_polyhole':'1'}),'printable':(ob5(),{'make_overhang_printable':'1'}),'reverse':(ob5(),{'overhang_reverse':'1'}),'combine':(ob5(),{'infill_combination':'1'}),'raft':(ob5(),{**NO,'raft_layers':'3'}),
 'beams':([dict(parts=[part('box',1),part('boxb',2)],R=rot(),cfg={},prof=None)],{'interlocking_beam':'1'}),'supportironing':(ob5(x=35),{**NO,'support_ironing':'1'}),'smoothing':(ob5(),{'max_volumetric_extrusion_rate_slope':['50','50']})}
def ctx(k):
    for p,c in ((r'^tree_support.*organic|^tree_support_(tip|top_rate|angle_slow|branch_diameter_angle)','organic'),(r'^tree_support','tree'),(r'^raft','raft'),(r'^support_ironing_','supportironing'),(r'^(support_(?!type|style)|small_support|bridge_no_support|max_bridge_length|enforce_support|independent_support)','support'),(r'^(support_style)','organic'),
      (r'^(prime_|wipe_tower|flush|ooze|standby|preheat|delta_temp|enable_tower|single_extruder|wiping|local_z_wipe|timelapse)','two colours'),(r'^(mmu_|interface_shells)','painted'),(r'^ironing_(?!type)','ironing'),(r'^fuzzy_skin_','fuzzy'),(r'^(wall_transition|wall_distribution|min_feature|min_bead|min_length|initial_layer_min_bead)','arachne'),
      (r'^(scarf_|seam_slope_(?!type))','scarf'),(r'^spiral_(?!mode$)','vase'),(r'^(skin_|skeleton_|infill_lock)','lockedzag'),(r'^lateral_|^infill_overhang_angle','lattice'),(r'^(infill_shift|symmetric)','crosszag'),(r'^brim_ears','ears'),(r'^brim_(?!type)','brim'),(r'^(skirt_|single_loop|draft_shield|min_skirt)(?!loops)','skirt'),
      (r'^hole_to_polyhole_','polyholes'),(r'^make_overhang_printable_','printable'),(r'^overhang_reverse_','reverse'),(r'^infill_combination_max','combine'),(r'^interlocking_','beams'),(r'^(max_vol.*segment|extrusion_rate_smoothing)','smoothing')):
        if re.search(p,k): return c
    return 'plain'
SKIP=re.compile(r'^(filename_format|compatible|inherits|post_process|notes|process_flow|small_area_infill_flow_compensation_model|calib_|wiping_volumes|top_color_pen|bottom_color_pen|dithering|local_z)')
OURS={'color_face_layers','gradient_face_layers','gradient_face_blend','gradient_face_travel','retract_after_outer_wall','gradient_fewer_tool_changes','wipe_tower_retract_on_crossing','color_core','color_core_filament','color_core_layers','color_core_walls','color_core_shell_layers','color_core_infill','seam_embedded_headroom'}
VAL={'xy_contour_compensation':['0.2','-0.2'],'xy_hole_compensation':['0.2','-0.2'],'elefant_foot_compensation':['0.3'],'elefant_foot_compensation_layers':['3'],'layer_height':['0.12','0.28'],'initial_layer_print_height':['0.3'],'wall_loops':['1','4','8'],'sparse_infill_density':['0%','40%','80%'],'top_shell_layers':['0','8'],'bottom_shell_layers':['0','8'],'top_shell_thickness':['2'],'bottom_shell_thickness':['2'],
 'resolution':['0.001','0.05'],'slice_closing_radius':['0','0.2'],'fill_multiline':['2'],'infill_direction':['0'],'solid_infill_direction':['0'],'sparse_infill_rotate_template':['0,45,90'],'solid_infill_rotate_template':['0,45,90'],'extra_solid_infills':['20'],'skirt_loops':['3'],'skirt_height':['20'],'raft_layers':['2','6'],'enforce_support_layers':['20'],'brim_width':['10'],'brim_object_gap':['0.2'],
 'only_one_wall_top':['0'],'min_skirt_length':['200'],'max_travel_detour_distance':['20'],'max_volumetric_extrusion_rate_slope':[['50','50']],'filter_out_gap_fill':['2'],'bridge_angle':['45'],'internal_bridge_angle':['45'],'print_flow_ratio':['0.95'],'ironing_angle':['45'],'ironing_inset':['0.5'],'top_surface_expansion':['1'],'max_bridge_length':['5'],'support_expansion':['1'],'support_angle':['45'],
 'support_interface_bottom_layers':['0'],'support_threshold_angle':['15','60'],'tree_support_wall_count':['1','2'],'wall_filament':['2'],'sparse_infill_filament':['2'],'solid_infill_filament':['2'],'support_filament':['2'],'support_interface_filament':['2'],'wipe_tower_filament':['2'],'mmu_segmented_region_max_width':['2'],'mmu_segmented_region_interlocking_depth':['0.5'],'tree_support_tip_diameter':['1.2'],'prime_tower_width':['60'],
 'slow_down_layers':['5'],'standby_temperature_delta':['-20'],'delta_temperature':['10'],'wipe_tower_rotation_angle':['45'],'wipe_tower_extra_rib_length':['10'],'raft_first_layer_expansion':['5'],'initial_layer_travel_speed':[['50%']],'travel_speed_z':['10'],'minimum_sparse_infill_area':['0','50'],'small_perimeter_threshold':[['5','5']],'default_jerk':[['12','12']],'default_junction_deviation':[['0.02','0.02']],'zaa_minimize_perimeter_height':['35'],
 'spiral_starting_flow_ratio':['0.5'],'spiral_finishing_flow_ratio':['0.5'],'spiral_mode_max_xy_smoothing':['50%'],'support_object_first_layer_gap':['0.5'],'raft_expansion':['5'],'external_infill_margin':['1'],'min_width_top_surface':['0%','500%'],'top_surface_density':['80%'],'bottom_surface_density':['80%'],'bridge_density':['80%'],'internal_bridge_density':['80%'],'infill_anchor':['0','1000'],'infill_anchor_max':['0','1000'],'brick_layers_flow_ratio':['1.05'],'seam_slope_start_height':['50%'],'small_support_perimeter_threshold':[['5','5']]}
def other(v,o):   # another plausible value: half, or 1.5 times where half is not allowed
    if isinstance(v,list): return [other(q,o) for q in v]
    m=re.match(r'^(-?[\d.]+)(%?)$',str(v))
    if not m: return None
    f=float(m[1]); lo=float(o['mn'] or -1e9); hi=float(o['mx'] or 1e9)
    if f==0: return None
    for g in (f*.5,f*1.5,f-1,f+1):
        if o['t'].startswith('coInt'): g=float(round(g))
        if lo<=g<=hi and g!=f and (not m[2] or g<=100 or not o['mx']): return '%g%s'%(g,m[2])
SURF=OPT['top_surface_pattern']['enum']; missing=[]
for c,(o,cfg) in CTX.items(): mk('c-'+c.replace(' ','-'),'Base plate',o,cfg,y=c)
def flat(v): return ','.join(v) if isinstance(v,list) else str(v)
def bed(c): return {}
for k,o in OPT.items():
    if SKIP.match(k): continue
    c=ctx(k); objs,base_=CTX[c]; cur=base_.get(k,C.get(k))
    if cur is None and k not in VAL and not o['t'].startswith(('coBool','coEnum')): missing.append(k); continue
    lst_=isinstance(cur,list)
    if k in VAL: vs=VAL[k]
    elif o['t'].startswith('coBool'): vs=[['0' if q in('1',True,'true') else '1' for q in cur] if lst_ else ('0' if cur in('1',True,'true') else '1')]
    elif o['t']=='coEnum': vs=[e for e in (SURF if k in('bottom_surface_pattern','internal_solid_infill_pattern') else o['enum']) if e!=cur]
    else: q=other(cur,o); vs=[q] if q and (not lst_ or None not in q) else []
    if not vs: missing.append(k); continue
    for v in vs:
        g=dict(base_); g[k]=v
        if k=='print_sequence': objs=[ob('ksr') for _ in range(4)]
        if k=='support_type': objs,g=CTX['tree'][0],{**NO,'support_style':'default','support_type':v}
        if k=='enable_support': objs=CTX['support'][0]
        n='s-%s-%s'%(k,re.sub(r'[^\w.+-]+','_',flat(v))[:40]); mk(n,'Setting',objs,g,x=flat(v),y=c); T[-1].update(key=k,label=o['lab'],cat=o['cat'],default=flat(cur) if cur is not None else '',ours=k in OURS)
# ---- D. five Benchies, only one of them with its own setting
for k,v in (('xy_contour_compensation','0.2'),('xy_contour_compensation','-0.2'),('xy_hole_compensation','0.2'),('xy_hole_compensation','-0.2'),('elefant_foot_compensation','0.3'),('wall_loops','5'),('sparse_infill_density','50%'),('sparse_infill_pattern','gyroid'),('wall_generator','arachne'),('fuzzy_skin','external'),('top_shell_layers','8'),('seam_position','back'),('ironing_type','top'),('enable_support','1'),('hole_to_polyhole','1'),('seam_slope_type','all'),('precise_outer_wall','0'),('brim_type','outer_only')):
    mk('o-%s-%s'%(k,v.replace('%','')),'One of five is different',[ob('benchy',cfg={k:v})]+ob5(4),x=v,y='one'); T[-1].update(key=k,label=OPT[k]['lab'],cat=OPT[k]['cat'])
json.dump(T,open(P+'tests.json','w'),indent=1); names=[t['name'] for t in T]; assert len(set(names))==len(names),[n for n in names if names.count(n)>1][:5]
print(len(T),'tests; settings',len({t['key'] for t in T if t['name'].startswith('s-')}),'of',len(OPT),'; without a value:',missing)
