# mk.py: test projects for the measurement: large Benchy with tree supports, detailed model with many triangles
import zipfile,re,math,sys
P='proj/'
def info(n):
    z=zipfile.ZipFile(P+n+'.3mf'); print('==',n,[(i.filename,i.file_size) for i in z.infolist() if i.file_size>3000][:8])
    t=z.read('Metadata/project_settings.config').decode()
    print({k:re.search('"%s": *("[^"]*"|\\[[^\\]]*\\])'%k,t).group(1)[:90] for k in ['enable_support','support_type','support_style','layer_height','printer_settings_id','wall_generator','sparse_infill_pattern','sparse_infill_density'] if re.search('"%s"'%k,t)})
    m=z.read('3D/3dmodel.model').decode(); print(re.findall(r'<item[^>]*>',m)[:6], re.findall(r'<component [^>]*>',m)[:6])
for n in sys.argv[1:]: info(n)
