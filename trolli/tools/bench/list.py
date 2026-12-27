one=lambda m,**k:[ob(m,**k)]
D=(0,0,1); TR={'enable_support':'1','support_type':'tree(auto)'}; NO={'enable_support':'1','support_type':'normal(auto)'}; NT={'enable_prime_tower':'0'}
# sizes
for s in (.5,1,2,3,4): make('t-size-%g'%s,'Size, one color',one('benchy',s=s))
for s in (.5,1,2,3): make('t-gsize-%g'%s,'Size, gradient',one('benchy',ext=4,s=s,anchor=D))
make('t-sizes-mix','Size, one color',[ob('benchy',s=s) for s in (.5,.7,.9,1,1.2,1.5,2)]); make('t-gsizes-mix','Size, gradient',[ob('benchy',ext=4,s=s,anchor=D) for s in (.5,.7,.9,1,1.2,1.5)])
make('t-gsizes-tilt','Size, gradient',[ob('benchy',ext=4,s=s,anchor=a) for s,a in ((.6,(1,0,0)),(.9,(0,1,0)),(1.2,(.7,0,.7)),(1.6,(0,.7,.7)))])
# rotations
for n,r in (('z17',dict(z=17)),('side',dict(x=90)),('back',dict(y=-90)),('tilt',dict(x=35,y=20,z=10)),('upside',dict(x=180))): make('t-rot-'+n,'Rotation',one('benchy',s=1.3,**r)); 
make('t-rot-gtilt','Rotation',one('benchy',ext=4,s=1.3,x=35,y=20,z=10,anchor=(.5,.5,.707)))
# layer heights
for h in ('0.08','0.12','0.28'): make('t-layer-'+h,'Layer height',one('benchy',s=1.5),{'layer_height':h})
make('t-layer-adaptive','Layer height',one('bunny',prof=1)); make('t-layer-gadaptive','Layer height',one('benchy',ext=4,s=1.5,prof=1,anchor=D)); make('t-layer-g0.12','Layer height',one('benchy',ext=4,anchor=D),{'layer_height':'0.12'})
# walls
for n,c in (('classic',{'wall_generator':'classic'}),('arachne',{'wall_generator':'arachne'}),('1wall',{'wall_loops':'1'}),('8walls',{'wall_loops':'8'}),('outerfirst',{'wall_sequence':'outer wall/inner wall'}),('thin',{'wall_generator':'classic','detect_thin_wall':'1'}),('scarf',{'seam_slope_type':'all'}),('nearest',{'seam_position':'nearest'}),('overhang',{'extra_perimeters_on_overhangs':'1','reduce_crossing_wall':'1'})): make('t-wall-'+n,'Walls and seams',one('ksr',s=1.2),c)
make('t-wall-garachne','Walls and seams',one('ksr',ext=4,anchor=D),{'wall_generator':'arachne'}); make('t-wall-paintseam','Walls and seams',one('bunny',paint='seam')); make('t-wall-vase','Walls and seams',one('bunny'),{'spiral_mode':'1','wall_loops':'1','top_shell_layers':'0','sparse_infill_density':'0%',**NT})
# infill
for f in 'zigzag crosszag lockedzag line grid triangles tri-hexagon cubic adaptivecubic quartercubic supportcubic lightning honeycomb 3dhoneycomb lateral-honeycomb lateral-lattice crosshatch tpmsd tpmsfk gyroid concentric hilbertcurve archimedeanchords octagramspiral'.split(): make('t-fill-'+f,'Infill pattern',one('bunny'),{'sparse_infill_pattern':f,'sparse_infill_density':'20%'})
make('t-fill-dense','Infill pattern',one('bunny'),{'sparse_infill_pattern':'gyroid','sparse_infill_density':'60%'}); make('t-fill-solid','Infill pattern',one('bunny',s=.8),{'sparse_infill_density':'100%','sparse_infill_pattern':'zigzag'})
make('t-fill-iron','Infill pattern',one('bunny'),{'ironing_type':'top'}); make('t-fill-combine','Infill pattern',one('bunny'),{'infill_combination':'1'})
for f in ('gyroid','adaptivecubic','lightning'): make('t-fill-g'+f,'Infill pattern',one('bunny',ext=4,s=.6,anchor=D),{'sparse_infill_pattern':f})
# supports
for m,q in (('bunny',dict(s=.8,x=55,y=15)),('table',{})):
    for n,c in (('grid',{**NO,'support_style':'grid'}),('snug',{**NO,'support_style':'snug'}),('slim',{**TR,'support_style':'tree_slim'}),('strong',{**TR,'support_style':'tree_strong'}),('hybrid',{**TR,'support_style':'tree_hybrid'}),('organic',{**TR,'support_style':'organic'})): make('t-sup-%s-%s'%(m,n),'Supports',one(m,**q),c)
make('t-sup-bunnytilt','Supports',one('bunny',x=60,y=20),{**TR,'support_style':'organic'}); make('t-sup-benchyside','Supports',one('benchy',s=1.5,x=50,z=20),{**TR,'support_style':'default'}); make('t-sup-interface','Supports',one('bunny',s=.8,x=55,y=15),{**TR,'support_style':'default','support_interface_filament':'2'})
make('t-sup-raft','Supports',one('ksr'),{**NO,'raft_layers':'3'}); make('t-sup-painted','Supports',one('bunny',x=40,paint='supports'),{'enable_support':'1','support_type':'tree(manual)'}); make('t-sup-gradient','Supports',one('benchy',ext=4,x=50,anchor=D),{**TR,'support_style':'organic'}); make('t-sup-lattice','Supports',one('lattice'),{**TR,'support_style':'organic'}); make('t-sup-many','Supports',[ob('table',s=s) for s in (.4,.5,.6,.7,.8,.9,1)],{**TR,'support_style':'tree_hybrid'})
# fuzzy skin
F=lambda t,n:{'fuzzy_skin':t,'fuzzy_skin_noise_type':n}
for n in ('classic','perlin','billow','ridgedmulti','voronoi'): make('t-fuzzy-'+n,'Fuzzy skin',one('bunny'),F('external',n))
make('t-fuzzy-allwalls','Fuzzy skin',one('benchy',s=1.5),F('allwalls','perlin')); make('t-fuzzy-arachne','Fuzzy skin',one('benchy',s=1.5),{**F('external','perlin'),'wall_generator':'arachne'}); make('t-fuzzy-painted','Fuzzy skin',one('bunny',paint='fuzzy'),{'fuzzy_skin_noise_type':'perlin'}); make('t-fuzzy-gradient','Fuzzy skin',one('benchy',ext=4,anchor=D),F('external','perlin'))
# several materials
two=lambda a,b,**k:[dict(parts=[part(a,1),part(b,2)],R=rot(**k),cfg={},prof=None)]
B={'interlocking_beam':'1'}
make('t-multi-beamoff','Several materials',two('box','boxb')); make('t-multi-beam','Several materials',two('box','boxb'),B); make('t-multi-beambig','Several materials',two('box','boxb',s=2.5),B); make('t-multi-beamturn','Several materials',two('box','boxb',z=30,x=25),{**B,'interlocking_beam_width':'0.6','interlocking_depth':'4'}); make('t-multi-beambenchy','Several materials',two('benchy','small'),B)
C3=[dict(parts=[part('cube0',1),part('cube1',2)],R=rot(),cfg={},prof=None)]
make('t-multi-cube','Several materials',C3); make('t-multi-cubes6','Several materials',[dict(parts=[part('cube0',1+i%3),part('cube1',1+(i+1)%3)],R=rot(z=15*i),cfg={},prof=None) for i in range(6)])
for k in ('stripes','patches','split'): make('t-multi-'+k,'Several materials',one('bunny',paint=k))
make('t-multi-depth','Several materials',one('bunny',paint='patches'),{'mmu_segmented_region_max_width':'3','mmu_segmented_region_interlocking_depth':'1'}); make('t-multi-notower','Several materials',one('benchy',paint='patches'),NT)
make('t-multi-byobject','Several materials',[ob('voron',ext=1+i%3) for i in range(6)],{'print_sequence':'by object'}); make('t-multi-gradbeam','Several materials',[dict(parts=[part('box',4,anchor=(1,0,0)),part('boxb',2)],R=rot(),cfg={},prof=None)],B)
# mechanical parts
for m in ('plate','gear','helical','lattice','tol','string','tower','ksr'): make('t-mech-'+m,'Mechanical parts',one(m))
make('t-mech-strong','Mechanical parts',one('plate'),{'wall_loops':'5','sparse_infill_density':'50%','sparse_infill_pattern':'cubic'}); make('t-mech-gears9','Mechanical parts',[ob(m,s=s,ext=e) for m in ('gear','helical') for s,e in ((.6,1),(.8,2),(1,3),(1.3,1))])
make('t-mech-negative','Mechanical parts',[dict(parts=[part('ksr',1),part('small',1,'negative_part')],R=rot(),cfg={},prof=None)]); make('t-mech-modifier','Mechanical parts',[dict(parts=[part('bunny',1),part('small',2,'modifier_part',{'sparse_infill_density':'60%','sparse_infill_pattern':'gyroid','wall_loops':'6'})],R=rot(),cfg={},prof=None)])
make('t-mech-glattice','Mechanical parts',one('lattice',ext=4,anchor=D)); make('t-mech-gplate','Mechanical parts',one('plate',ext=4,anchor=(1,0,0)))
# very detailed models
make('t-detail-ball','Very detailed',one('ball')); make('t-detail-ball2','Very detailed',one('ball',s=2.5)); make('t-detail-gball','Very detailed',one('ball',ext=4,anchor=D)); make('t-detail-ballsup','Very detailed',one('ball'),{**TR,'support_style':'organic'})
# everything at once
make('t-all-figure','Everything at once',one('bunny',ext=4,s=.7,x=55,y=15,anchor=D),{**TR,'support_style':'organic','wall_generator':'arachne','sparse_infill_pattern':'gyroid','ironing_type':'top'})
make('t-all-bunny','Everything at once',one('bunny',ext=4,x=30,z=20,prof=1,anchor=(.5,0,.866)),{**TR,'support_style':'tree_hybrid','sparse_infill_pattern':'adaptivecubic','fuzzy_skin':'external','fuzzy_skin_noise_type':'perlin','seam_slope_type':'none'})
make('t-all-plate','Everything at once',[ob('benchy',ext=4,anchor=(1,0,0)),ob('bunny',paint='patches',s=.7,x=40),ob('gear',ext=2),ob('lattice',ext=3),ob('bunny',ext=1,s=.5,x=60),ob('ksr',ext=4,anchor=D),ob('tol',ext=2)],{**TR,'support_style':'organic','sparse_infill_pattern':'gyroid'})
# another printer
for n,o,c in (('benchy',one('benchy',s=1.5),{}),('bunny',one('bunny'),{'sparse_infill_pattern':'gyroid'}),('figure',one('bunny',s=.8,x=55,y=15),{**TR,'support_style':'organic'}),('scarf',one('ksr'),{'seam_slope_type':'all'}),('plate',one('plate'),{'wall_generator':'arachne'})): make('t-vyper-'+n,'Anycubic Vyper',o,c,b=VY)
