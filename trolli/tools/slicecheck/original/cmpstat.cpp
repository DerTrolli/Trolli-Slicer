// cmpstat file.gcode : numbers of a sliced file per line type. Prints "key value" lines. Read only.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>
using namespace std;
struct Mv { float x0,y0,x1,y1; float z,e,f,acc,fan; int type,layer,tool; char wipe; char arc; float ret; bool after_tc; };
static double tri(double l,double v,double a){ if(l<=0||v<=0) return 0; a=max(a,1.); double d=v*v/a; return l>=d? l/v+v/a : 2*sqrt(l/a); }
int main(int argc,char**argv){
  ifstream in(argv[1]); string l; vector<string> tn; map<string,int> ti; auto tid=[&](const string&s){auto it=ti.find(s); if(it!=ti.end())return it->second; tn.push_back(s); return ti[s]=int(tn.size())-1;};
  int type=tid("start"),layer=0,tool=0; double x=0,y=0,z=0,f=0,acc=5000,fan=0; bool wipe=false,tc=false,hadcustom=false; vector<Mv> M; string esttime,plastic;
  map<int,double> ret,pos; struct Ev{int tool;double p,r;bool tc;int type;int layer;}; vector<Ev> E; map<int,int> open; double zt=0,et=0; int T=0; map<string,long> misc; vector<pair<int,double>> firstZ; double minz=1e9; string firstorder; 
  double cureE=0; map<int,double> fmap;
  while(getline(in,l)){ if(!l.empty()&&l.back()=='\r')l.pop_back(); if(l.empty())continue;
    if(l[0]==';'){ if(!l.compare(0,6,";TYPE:")){ type=tid(l.substr(6)); if(l.substr(6)=="Custom"&&layer>0) hadcustom=true; else hadcustom=false; if(layer==1&&(firstorder.size()<600)) {string s="T"+to_string(tool)+":"+l.substr(6)+" > "; if(firstorder.size()<s.size()||firstorder.compare(firstorder.size()-s.size(),s.size(),s)) firstorder+=s;} }
      else if(!l.compare(0,13,";LAYER_CHANGE")) ++layer; else if(!l.compare(0,11,";WIPE_START")) wipe=true; else if(!l.compare(0,9,";WIPE_END")) wipe=false;
      else if(l.find("estimated printing time (normal mode)")!=string::npos) esttime=l.substr(l.find('=')+2);
      else if(l.find("; total filament used [g]")!=string::npos) plastic=l.substr(l.find('=')+2);
      continue; }
    if(hadcustom) continue;
    string c=l.substr(0,l.find(';'));
    if(c[0]=='T'&&isdigit(c[1])){ int t=atoi(c.c_str()+1); if(t!=tool&&layer>0)++T; tool=t; tc=true; continue; }
    if(!c.compare(0,4,"M106")||!c.compare(0,4,"M107")){ int p=0; double s=c[3]=='7'?0:255; size_t q=c.find(" P"); if(q!=string::npos)p=atoi(c.c_str()+q+2); q=c.find(" S"); if(q!=string::npos&&c[3]=='6') s=atof(c.c_str()+q+2); if(p==0) fan=s/2.55; if(layer>0) misc["M106 P"+to_string(p)]++; continue; }
    size_t q=c.find("ACCEL="); if(q!=string::npos&&!c.compare(0,12,"SET_VELOCITY")){ acc=atof(c.c_str()+q+6); continue; }
    if(!(c.size()>2&&c[0]=='G'&&(c[1]>='0'&&c[1]<='3')&&c[2]==' ')) continue;
    auto g=[&](char k,double&v){ size_t p=0; while((p=c.find(k,p+1))!=string::npos) if(c[p-1]==' '){ v=strtod(c.c_str()+p+1,nullptr); return true;} return false; };
    static bool rel=false; double nx=x,ny=y,nz=z,e=0,v; bool hx=g('X',nx),hy=g('Y',ny),hz=g('Z',nz); if(g('F',v))f=v; bool he=g('E',e); bool arc=c[1]=='2'||c[1]=='3';
    if(layer==0){ if(hx)x=nx; if(hy)y=ny; if(hz&&nz<50)z=nz; continue; }
    if(hz&&!hx&&!hy&&l.find("G1 Z1.5 F600")==0){ zt+=1.5/10; z+=1.5; continue; } // relative lift of the tool change
    double d=hypot(nx-x,ny-y);
    if(he&&e<0){ if(ret[tool]<0.05){ E.push_back({tool,pos[tool],0,false,M.empty()?type:M.back().type,layer}); open[tool]=int(E.size())-1; } ret[tool]-=e; pos[tool]+=e; if(open.count(tool)) E[open[tool]].r=max(E[open[tool]].r,ret[tool]); }
    if(he&&e>0){ ret[tool]=max(0.,ret[tool]-e); pos[tool]+=e; if(tc&&open.count(tool)) E[open[tool]].tc=true; }
    if(d<1e-6||arc){ if(hz&&nz!=z) zt+=fabs(nz-z)/max(1.,f/60); if(he) et+=fabs(e)/max(1.,f/60); }
    if((hx||hy)&&d>1e-6&&!arc){ M.push_back({float(x),float(y),float(nx),float(ny),float(nz),float(e),float(f/60),float(acc),float(fan),type,layer,tool,char(wipe),char(0),float(ret[tool]),tc}); if(e>0) {tc=false; if(layer==1) minz=min(minz,nz);} }
    else if(he) M.push_back({float(x),float(y),float(x),float(y),float(nz),float(e),float(f/60),float(acc),float(fan),type,layer,tool,char(wipe),char(0),float(ret[tool]),tc});
    x=nx;y=ny;z=nz;
  }
  // mask of the printed outline, per layer
  double bx0=1e9,by0=1e9,bx1=-1e9,by1=-1e9; for(auto&m:M) if(m.e>0){ bx0=min<double>(bx0,min(m.x0,m.x1));bx1=max<double>(bx1,max(m.x0,m.x1));by0=min<double>(by0,min(m.y0,m.y1));by1=max<double>(by1,max(m.y0,m.y1)); }
  const double C=0.25; int NX=int((bx1-bx0)/C)+12,NY=int((by1-by0)/C)+12; vector<vector<bool>> air(layer+2); auto cx=[&](double v){return int((v-bx0)/C)+5;}; auto cy=[&](double v){return int((v-by0)/C)+5;};
  { vector<vector<size_t>> by(layer+2); for(size_t i=0;i<M.size();++i) if(M[i].e>0&&M[i].layer<=layer) by[M[i].layer].push_back(i);
    for(int L=1;L<=layer;++L){ vector<char> g(size_t(NX)*NY,0); for(size_t i:by[L]){ auto&m=M[i]; double d=hypot(m.x1-m.x0,m.y1-m.y0); int n=max(1,int(d/0.1)); for(int k=0;k<=n;++k){ double t=double(k)/n; int a=cx(m.x0+t*(m.x1-m.x0)),b=cy(m.y0+t*(m.y1-m.y0)); for(int p=-1;p<=1;++p)for(int q=-1;q<=1;++q) if(a+p>=0&&b+q>=0&&a+p<NX&&b+q<NY) g[size_t(b+q)*NX+a+p]=1; } }
      vector<int> st; auto push=[&](int a,int b){ if(a<0||b<0||a>=NX||b>=NY)return; auto&v=g[size_t(b)*NX+a]; if(v)return; v=2; st.push_back(b*NX+a); }; push(0,0); while(!st.empty()){ int s=st.back(); st.pop_back(); int a=s%NX,b=s/NX; push(a+1,b);push(a-1,b);push(a,b+1);push(a,b-1);} 
      auto&A=air[L]; A.assign(size_t(NX)*NY,false); for(size_t i=0;i<g.size();++i) A[i]=g[i]==2; } }
  auto is_air=[&](int L,double px,double py){ int a=cx(px),b=cy(py); if(a<0||b<0||a>=NX||b>=NY) return true; size_t i=size_t(b)*NX+a; return air[L][i]&&(L<2||air[L-1][i]); };
  struct S{double len=0,e=0,t=0,vl=0,fl=0,al=0,vmax=0; long n=0,ret=0;double tmp=0; double longest=0; long pieces=0;}; map<string,S> P,F; long trn=0,oan=0,oawet=0,wetlong=0,twn=0; double trmm=0,oamm=0,oawetmm=0,trt=0,twmm=0,owtf=0; map<string,long> wetfrom;
  // runs
  { double rl=0,rv=0,ra=0; int rt=-1; float dx=0,dy=0; bool rx=false; int rlay=0; auto flush=[&](){ if(rl>0){ double t=tri(rl,rv,ra); if(rx){ S&s=P[tn[rt]]; s.t+=t; s.longest=max(s.longest,rl); s.pieces++; if(rlay==1)F[tn[rt]].t+=t; } else trt+=t; } rl=0; };
    for(auto&m:M){ double d=hypot(m.x1-m.x0,m.y1-m.y0); if(d<1e-6){ flush(); rt=-1; continue; } bool ex=m.e>0; float ux=(m.x1-m.x0)/d,uy=(m.y1-m.y0)/d; if(rt!=m.type||rx!=ex||ux*dx+uy*dy<0.97||fabs(rv-m.f)>1) flush(); rl+=d; rv=m.f; ra=m.acc; rt=m.type; rx=ex; dx=ux;dy=uy; rlay=m.layer; if(ex){ for(S*s:{&P[tn[m.type]],m.layer==1?&F[tn[m.type]]:(S*)nullptr}) if(s){ s->len+=d; s->e+=m.e; s->vl+=d*m.f; s->fl+=d*m.fan; s->al+=d*m.acc; s->vmax=max<double>(s->vmax,m.f);} } } flush(); }
  // travels
  { double d=0,o=0; bool act=false; int ft=-1; double r=0; for(auto&m:M){ double q=hypot(m.x1-m.x0,m.y1-m.y0); if(m.e>0&&q>1e-6){ if(act&&d>0){ ++trn; trmm+=d; bool tw=ft>=0&&(tn[ft]=="Prime tower")!=(tn[m.type]=="Prime tower"); if(tw){++twn;twmm+=d;} if(o>0.75){ ++oan; oamm+=o; if(r<0.05){ ++oawet; oawetmm+=o; wetfrom[(ft<0?string("?"):tn[ft])+">"+tn[m.type]]++; } } if(d>3&&r<0.05) ++wetlong; } act=false; d=o=r=0; ft=m.type; }
      else { if(q>1e-6&&!m.wipe){ act=true; d+=q; int n=max(1,int(q/0.1)); int c=0; for(int k=0;k<n;++k){ double t=(k+.5)/n; c+=is_air(m.layer,m.x0+t*(m.x1-m.x0),m.y0+t*(m.y1-m.y0)); } o+=q*c/n; } r=max<double>(r,m.ret); } } }
  // retractions
  map<int,vector<double>> pp; long rn=0,rtc=0; double ramt=0; map<string,long> rby; for(auto&e:E){ if(e.r<0.05)continue; if(e.tc){++rtc;continue;} ++rn; ramt+=e.r; rby[tn[e.type]]++; pp[e.tool].push_back(e.p); }
  long mx=0,over=0; double len=0; long same=0; for(auto&[t,v]:pp){ size_t a=0; for(size_t b=0;b<v.size();++b){ while(v[b]-v[a]>10) ++a; long c=long(b-a+1); mx=max(mx,c); if(c>15)++over; } }
  { map<int,vector<pair<double,int>>> sw; for(auto&e:E) if(!e.tc&&e.r>=0.05){ sw[e.tool].push_back({e.p-e.r,1}); sw[e.tool].push_back({e.p,-1}); } for(auto&[t,v]:sw){ sort(v.begin(),v.end()); long c=0; for(auto&q:v){ c+=q.second; same=max(same,c);} } }
  double tot=0; for(auto&[k,s]:P) tot+=s.e;
  // outer wall pieces and seams
  struct Q{double sx,sy,ex,ey,len;int layer;}; vector<Q> O; { bool on=false; Q q{}; for(auto&m:M){ double d=hypot(m.x1-m.x0,m.y1-m.y0); bool ow=m.e>0&&d>1e-6&&(tn[m.type]=="Outer wall"||tn[m.type]=="Overhang wall"); if(ow){ if(!on){ q={m.x0,m.y0,0,0,0,m.layer}; on=true; } q.ex=m.x1;q.ey=m.y1;q.len+=d; } else if(on){ O.push_back(q); on=false; } } if(on)O.push_back(q); }
  long closed=0,shortp=0; vector<double> sd; { map<int,vector<Q*>> by; for(auto&q:O) by[q.layer].push_back(&q); for(auto&q:O){ if(hypot(q.sx-q.ex,q.sy-q.ey)<0.6&&q.len>2)++closed; if(q.len<3)++shortp; auto it=by.find(q.layer-1); if(it==by.end())continue; double b=1e9; for(Q*p:it->second) b=min(b,hypot(p->sx-q.sx,p->sy-q.sy)); sd.push_back(b);} sort(sd.begin(),sd.end()); }
  long s1=0; for(double v:sd) s1+=v<1; 
  printf("time %s\ng %s\nlayers %d\nchanges %d\n",esttime.c_str(),plastic.c_str(),layer,T);
  for(auto&[k,s]:P) printf("type|%s|%.0f|%.1f|%.0f|%.1f|%.0f|%.0f|%.1f|%.4f|%.1f|%ld\n",k.c_str(),s.len,s.e,s.t,s.vl/max(1e-9,s.len),s.vmax,s.al/max(1e-9,s.len),s.fl/max(1e-9,s.len),s.e*2.4053/max(1e-9,s.len),s.longest,s.pieces);
  for(auto&[k,s]:F) printf("first|%s|%.0f|%.1f|%.0f|%.1f|%.1f|%.4f\n",k.c_str(),s.len,s.e,s.t,s.vl/max(1e-9,s.len),s.fl/max(1e-9,s.len),s.e*2.4053/max(1e-9,s.len));
  printf("firstz %.3f\nfirstorder %s\n",minz,firstorder.c_str());
  printf("travels %ld\ntravel_m %.2f\ntravel_s %.0f\nz_s %.0f\nretract_s %.0f\nopen_n %ld\nopen_m %.2f\nopen_wet_n %ld\nopen_wet_mm %.0f\nwet_over3 %ld\ntower_ways %ld\ntower_way_m %.2f\n",trn,trmm/1000,trt,zt,et,oan,oamm/1000,oawet,oawetmm,wetlong,twn,twmm/1000);
  for(auto&[k,n]:wetfrom) printf("wetfrom|%s|%ld\n",k.c_str(),n);
  printf("retractions %ld\nretract_mm %.0f\nretract_tc %ld\nper10mm %.2f\nmax_in_10mm %ld\nover15_in_10mm %ld\nsame_mm_max %ld\n",rn,ramt,rtc,rn*10/max(1.,tot),mx,over,same);
  for(auto&[k,n]:rby) printf("retafter|%s|%ld\n",k.c_str(),n);
  printf("outer_pieces %zu\nouter_closed %ld\nouter_short %ld\nseam_median %.2f\nseam_within1 %.1f\n",O.size(),closed,shortp,sd.empty()?0:sd[sd.size()/2],sd.empty()?0:100.*s1/sd.size());
  for(auto&[k,n]:misc) printf("fancmd|%s|%ld\n",k.c_str(),n);
}
