# curaset.py <resources/definitions> <out.json> key=value...: works out all Cura settings from the official definition, the way Cura's own program does before it calls CuraEngine
import json,sys,math
D,out=sys.argv[1:3]; over={}
for q in sys.argv[3:]:
    k,v=q.split('=',1)
    try: over[k]=json.loads(v)
    except Exception: over[k]=v
S={}
def walk(c):
    for k,v in c.items():
        if v.get('type')!='category': S[k]=v
        walk(v.get('children',{}))
for f in ('fdmprinter','fdmextruder'): walk(json.load(open('%s/%s.def.json'%(D,f)))['settings'])
val={}; busy=set(); bad=[]
class Env(dict):
    def __missing__(s,k):
        if k in S or k in over: return get(k)
        raise KeyError(k)
F=dict(math=math,resolveOrValue=lambda k:get(k),extruderValue=lambda e,k:get(k),extruderValues=lambda k:[get(k)],anyExtruderNrWithOrDefault=lambda *a:0,anyExtruderWithMaterial=lambda *a:0,defaultExtruderPosition=lambda:0,valueFromContainer=lambda k,i=0:get(k),extruderValueFromContainer=lambda e,k,i=0:get(k),round=round,max=max,min=min,int=int,float=float,abs=abs,any=any,all=all,sum=sum,len=len,map=map,str=str,set=set,list=list,range=range,sorted=sorted)
def get(k):
    if k in val: return val[k]
    if k in over: val[k]=over[k]; return val[k]
    d=S[k]; v=d.get('default_value')
    if 'value' in d and k not in busy:
        busy.add(k)
        e=d['value']
        if isinstance(e,str):
            try: v=eval(e,{'__builtins__':{},**F},Env())
            except Exception as x: bad.append((k,e[:60],repr(x)[:60]))
        else: v=e
        busy.discard(k)
    val[k]=v; return v
for k in list(S): get(k)
json.dump(val,open(out,'w')); print(len(val),'settings, not resolved:',bad)
