import json
o=json.load(open('ramgrp.json')); b=dict(o['idle2']); a=dict(o['idle1'])
st=b.pop('Stand-in for the graphics card'); sa=a.pop('Stand-in for the graphics card')
note={'Tables for the preview':'where each coloured line is drawn','List of all moves':'2 million entries','Models in the 3D view':'meshes and search trees for clicking','Fonts and icons':'pictures of all letters','Main window and pages':'also pages you never open','Presets, twice':'second copy for the compare dialog','Loaded models':'','Line list for rewriting the file':'','Slicing data':'','Everything else':''}
rows=sorted(b.items(),key=lambda x:-x[1]); mx=rows[0][1]
def hb(rs,mx,col): return '<div class="hb">'+''.join(f'<span>{k}'+(f'<br><small style="color:var(--soft)">{note.get(k)}</small>' if note.get(k) else '')+f'</span><div class="t"><i style="width:{100*v/mx:.1f}%;background:var(--{col})"></i></div><span>{v:.0f} MB</span>' for k,v in rs)+'</div>'
open('sec-ram.html','w').write(f'''<section class="sea"><h2>Where the RAM goes in the window</h2>
<p>Before slicing, the window holds {sum(a.values()):.0f} MB of data. With the preview of your four Benchies it is {sum(b.values()):.0f} MB, and more than half of that is only there to draw the preview.</p>
{hb(rows,mx,'w')}
<p style="margin-top:18px;font-size:15px">Not counted here: {st/1000:.1f} GB that the test server needs because it has no graphics card. On your PC, the drawing data goes to the RTX 4090 instead. Program files, libraries and memory that was freed but not given back come on top: about 0.5 GB.</p></section>''')
print(sum(a.values()),sum(b.values()))
