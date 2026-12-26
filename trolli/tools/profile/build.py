import json,os
r=lambda f,d='': open(f).read() if os.path.exists(f) else d
j=lambda s: json.dumps(json.loads(s),separators=(',',':'),ensure_ascii=False).replace('</','<\\/')
t=r('tpl.html')
for k in('HEAD','RAM','SAVE'): t=t.replace('<!--%s-->'%k,r('sec-%s.html'%k.lower()))
for k,f,d in(('DATA','page/data.json','{}'),('PLAIN','plain.json','{}'),('LAYERS','layers.json','[]'),('SAVINGS','savings.json','[]')): t=t.replace('/*%s*/'%k,j(r(f,d)))
open('page/index.html','w').write(t); print(len(t))
