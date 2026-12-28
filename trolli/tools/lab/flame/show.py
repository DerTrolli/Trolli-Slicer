import json,glob,sys
r=json.load(open(glob.glob(sys.argv[1])[0])); k=sys.argv[2]; mn=float(sys.argv[3]); dep=int(sys.argv[4])
def p(t,d,m,tot):
    if t[1]<m or d>dep: return
    print(" "*d,round(100*t[1]/tot,1),t[0][:90])
    for c in (t[2] if len(t)>2 else []): p(c,d+1,m,tot)
t=r["trees"][k]; print(k,round(t[1],1)); p(t,0,t[1]*mn/100,t[1])
if len(sys.argv)>5:
    for x in r["tables"][k]["self"][:int(sys.argv[5])]: print(' ',round(100*x[1]/t[1],1),x[0])
