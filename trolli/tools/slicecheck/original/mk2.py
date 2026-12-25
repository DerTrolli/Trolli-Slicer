exec(open("mkcmp.py").read().split("variant(\"x-plain\",\"b1\"")[0])
one="1,2,1,1,50,0,g,w,m2,z0,xa0,xb0,d0,o0,u1"
mix={"mixed_filament_definitions":one}
variant("base","mixz",mix,ext=[4])
variant("base","mixzpaint",mix,only=[0,1],ext=[1],paint={0:"1C",1:"1C",4:"1C",5:"1C",8:"0C",9:"0C"})
variant("base","mixzbrim",{**mix,"brim_type":"outer_only"},only=[0,1],ext=[4])
variant("base","c2draft",{"skirt_loops":"2","skirt_type":"combined","skirt_height":"20"},only=[0,1],ext=[1,2])
variant("x-plain","b1mixz",{**mix,"dithering_local_z_mode":"1","dithering_local_z_whole_objects":"1"},only=[0],ext=[4])
