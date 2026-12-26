import json,glob,sys
r=json.load(open(glob.glob(sys.argv[1])[0])); B=r["bin"]; c=r["cores"]; ms=r["mainstack"]
# main thread step per bin; cores busy
import re
SK={"main","CLI::run","[parallel]","GCode::do_export","GCode::_do_export","_BBS_3MF_Importer::load_model_from_file","load_bbs_3mf"}
o=[]
for i,(x,s) in enumerate(zip(c,ms)):
    k=[y for y in s if y not in SK][:3]; k=" > ".join(k)
    if o and o[-1][0]==k: o[-1][2]+=1; o[-1][3]+=x
    else: o.append([k,i,1,x])
for k,i,n,x in o: print("%5.1fs %4.1fs %4.1f cores  %s"%(i*B/1000,n*B/1000,x/n,k[:120]))
