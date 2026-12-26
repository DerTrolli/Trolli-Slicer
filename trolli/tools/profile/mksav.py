import json,os
S=[]
ok='G-code should stay the same'; 
def a(g,save,title,plain,effort,scope,detail,extra=None):
    S.append(dict(g=g,save=save,title=title,plain=plain,tags=[[ok,'ok'],['Effort: '+effort],[scope]]+(extra or []),detail=detail))
P=json.load(open('proof.json')) if os.path.exists('proof.json') else None
if P:
    for x in P: S.append(dict(g='Built and measured in the test version',**x))
T='Next: waiting time, checked in the code'
a(T,'0.6 s','Plan the gradient on all cores','For each layer the plan is made alone, although the layers do not need each other. All cores can share it.','small','Gradient prints','PrintObjectSlice.cpp:4371-4701. 827 ms on one core for the four Benchies, 0.6 to 0.7 s of that can go.')
a(T,'0.7 s','Reuse the seam check for equal models','The slicer tests 750,000 lines of sight per model to hide the seam, and repeats that for each of four equal Benchies.','small','Plates with copies','SeamPlacer.cpp:808, 1707. 0.23 s per copy, if the copies have exactly the same rotation and size. Nothing for a single model.')
a(T,'0.5 s','Prepare the colour areas before writing','The one core that writes the G-code first works out which area has which colour. Idle cores can do that ahead.','medium','Gradient prints','GCode.cpp:6345-6507 and 4469-4494. 576 ms on the core that everything waits for.')
a(T,'0.5 s','Rewrite the finished file with fewer copies','To add progress and preheating, every line of the file is copied several times. Most lines never change.','small to medium','Every print','GCodeProcessor.cpp:4460-4958. 0.20 to 0.25 s for the preheat search and 0.25 to 0.35 s for the rest, of 0.88 s.')
a(T,'0.4 s','Faster settings and text output while writing','Settings are looked up by name again for every pass, and height tags go through a slow text function.','small','Mostly gradient prints','GCode.cpp:5916, 7303, 7815, 9009, 9540. Lookup up to 0.17 s, text 0.10 to 0.15 s, gradient heights calculated once instead of twice 0.08 to 0.15 s.')
a(T,'0.4 s','Share the branches of one big tree support','One big tree is drawn by one core while the others wait.','medium','Tree supports','TreeSupport3D.cpp:3849, 4003. Up to 0.4 s of 9.4 s for the big Vyper Benchy, 0.13 s for the big gradient Benchy.')
a(T,'0.3 s','Tree supports: skip outlines nobody reads','Some helper outlines are calculated for every layer but only used in rare cases.','small','All tree supports','TreeSupport.cpp:1246 and following. 0.25 to 0.3 s of 9.4 s.')
a(T,'0.4 s','Supports off: shorten the warning check','With supports off, the check for missing supports prepares data that it never uses.','small','Very detailed models','TreeSupport.cpp:882-892, Model.cpp:3814. 0.4 s for the ball with 2 million triangles, about 0.05 s for a Benchy.')
a(T,'0.4 s','Do not copy the filament library at every start','Each start deletes the shared filament library and copies it again, even if nothing changed.','small','Every start','PresetUpdater.cpp:1423. File times on your disk confirm it: 0.43 s at the last start.')
M='Next: RAM, checked in the code'
a(M,'200 MB','Slimmer tables for the preview','The preview keeps many values per movement that it needs only once or could store in a single bit.','medium','Every sliced plate','PathData.cpp:446-655. 109 + 71 + 22 MB, calculated from the sizes of the entries.')
a(M,'110 MB','Free preview tables that are already on the graphics card','After upload, a second copy stays in RAM.','small','Every sliced plate','PathData.cpp:325, 504. Works together with the item above.')
a(M,'75 MB','Smaller entry per movement','Each of the 2 million movements takes 104 bytes. 68 are enough.','medium','Every print','GCodeProcessor.hpp:152. For big models the peak drops by up to 113 MB, because the list doubles its size while it grows.')
a(M,'99 MB','Free letter pictures and copies of the presets after the start','The picture of all letters stays in RAM after upload, and the compare dialog holds a second and third copy of all presets.','small','Always, even with an empty plate','ImGuiWrapper.cpp:2792, MainFrame.hpp:410. 55 + 16 + 29 MB.')
a(M,'70 MB','Drop unused tables','Search trees for mouse clicks contain two tables nobody reads, and the list of line ends exists twice.','small','Always','MeshUtils and AABBMesh: 36 MB for four Benchies. GCodeViewer.cpp:547: 34 MB.')
a(M,'250 MB','Load detailed models without five empty texts per triangle','While loading, every triangle gets five text fields, even without any paint.','small','Very detailed models','bbs_3mf.cpp:3706-3711. Lowers the hump while loading from 559 to about 310 MB and saves about 0.2 s. The peak of a whole slice comes later and stays the same.')
B='Bigger steps, or not proven'
S.append(dict(g=B,save='Open',title='A newer polygon library (Clipper2)',plain='Polygon cutting is the biggest single block: a third to half of all computing. The newer library is faster, but it draws slightly different lines.',tags=[['G-code changes','no'],['Effort: large'],['Everything']],detail='14.7 of 43 s of computing for the four Benchies. Only makes sense together with the move to Snapmaker Orca 2.5, followed by test prints.'))
S.append(dict(g=B,save='Open',title='Better compiler settings',plain='The program is built without the optimisation that works across all files. It might help everywhere, but nobody has measured it here.',tags=[['Must be compared','no'],['Effort: small to try'],['Everything']],detail='Link-time optimisation. Settings for one processor type (-march) are out: they can change the G-code.'))
S.append(dict(g=B,save='0.45 s',title='Build unused pages only when needed',plain='Bambu pages, calibration and the compare window are built at every start.',tags=[[ok,'ok'],['Effort: medium'],['Risk of crashes','no']],detail='MainFrame.cpp:1293, 1317. Also about 56 MB. Many places expect these pages to exist, so one missed place would crash the program.'))
json.dump(S,open('savings.json','w'),ensure_ascii=False); print(len(S))
