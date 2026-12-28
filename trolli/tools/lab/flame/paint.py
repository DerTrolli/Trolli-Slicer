import zipfile,json,re
P='slicetest/proj/'
def mk(out,src,cfg):
    zi=zipfile.ZipFile(P+src+'.3mf'); zo=zipfile.ZipFile(P+out+'.3mf','w',zipfile.ZIP_DEFLATED); n=0
    for i in zi.infolist():
        d=zi.read(i)
        if i.filename=='Metadata/project_settings.config':
            c=json.loads(d); c.update(cfg); x=c.get('different_settings_to_system')
            if x:
                k=[q for q in x[0].split(';') if q]; k+= [q for q in cfg if q not in k]; x[0]=';'.join(k)
            d=json.dumps(c,indent=4).encode()
        elif i.filename.endswith('.model') and b'<triangle ' in d:
            k=[-1]
            def f(m):
                k[0]+=1; t=k[0]; a=''
                if t%5<2 and (t//300)%2: a+=' paint_supports="4"'
                elif (t//300)%5==0: a+=' paint_supports="8"'
                if (t//200)%4==1: a+=' paint_seam="4"'
                if (t//200)%4==3: a+=' paint_seam="8"'
                if t%97==0: a+=' paint_supports="{}"'.format('448') if 'paint_supports' not in a else ''
                if (t//500)%3==0 and cfg.get('fz'): a+=' paint_fuzzy_skin="4"'
                if t%50==0: a+=' face_property="1 0.5"'
                return m.group(1)+a+'/>'
            d=re.sub(r'(<triangle [^>]*?)/>',f,d.decode()).encode(); n+=k[0]+1
        zo.writestr(i,d)
    zo.close(); print(out,n)
mk('pnt-auto','vy-tree',{'enable_support':'1'})
mk('pnt-manual','vy-tree',{'enable_support':'1','support_type':'tree(manual)'})
mk('pnt-normal','vy-tree',{'enable_support':'1','support_type':'normal(manual)'})
mk('pnt-seam','mybenchies',{'seam_position':'nearest'})
mk('pnt-fuzzy','vy-benchy',{'fz':'1'})
