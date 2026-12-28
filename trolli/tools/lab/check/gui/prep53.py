# prep53.py <view: simple|advanced|develop> <release json or ""> [language]: fresh settings folder for a window test
import json,shutil,sys,re
shutil.rmtree("check/gui/data",True); shutil.copytree("check/gui/data-orig","check/gui/data",symlinks=True)
p="check/gui/data/Snapmaker_Orca.conf"; s=open(p).read(); i=s.rindex("}")+1; d=json.loads(s[:i]); a=d["app"]
a["user_mode"]=sys.argv[1]; a["update_check"]="true"
if sys.argv[2]: a["update_check_url"]="file:///g/"+sys.argv[2]
if len(sys.argv)>3: a["language"]=sys.argv[3]
open(p,"w").write(json.dumps(d,indent=4)+"\n"); print(a["user_mode"],a.get("update_check_url"),a.get("language"),"checksum line dropped:",repr(s[i:i+60]))
