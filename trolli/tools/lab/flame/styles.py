import zipfile,json,sys
P='slicetest/proj/'
V={'slim':('tree(auto)','tree_slim'),'strong':('tree(auto)','tree_strong'),'hybrid':('tree(auto)','tree_hybrid'),'organic':('tree(auto)','tree_organic'),'normal':('normal(auto)','default'),'snug':('normal(auto)','snug')}
names=[]
for src in ('vy-tree','fl-bigtree'):
    for n,(t,s) in V.items():
        out=f'sty-{src[:2]}-{n}'; names.append(out)
        zi=zipfile.ZipFile(P+src+'.3mf'); zo=zipfile.ZipFile(P+out+'.3mf','w',zipfile.ZIP_DEFLATED)
        for i in zi.infolist():
            d=zi.read(i)
            if i.filename=='Metadata/project_settings.config':
                c=json.loads(d); c['support_type']=t; c['support_style']=s; c['enable_support']='1'
                x=c.get('different_settings_to_system')
                if x:
                    k=[q for q in x[0].split(';') if q]
                    for q in ('support_type','support_style','enable_support'):
                        if q not in k: k.append(q)
                    x[0]=';'.join(k)
                d=json.dumps(c,indent=4).encode()
            zo.writestr(i,d)
        zo.close()
print(' '.join(names))
