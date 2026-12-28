#include <cstdio>
#include <chrono>
#include <random>
#include <map>
#include <unordered_map>
#include <cmath>
#define CLIPPERLIB_NAMESPACE_PREFIX Ref
#include "ref/clipper.hpp"
#undef clipper_hpp
#undef CLIPPERLIB_NAMESPACE_PREFIX
#undef CLIPPER_VERSION
#undef use_lines
#define CLIPPERLIB_NAMESPACE_PREFIX New
#include "new/clipper.hpp"
namespace R=Ref::ClipperLib; namespace N=New::ClipperLib;
using P=std::vector<std::vector<std::pair<int64_t,int64_t>>>;
template<class L> auto conv(const P&p){ typename L::Paths r; for(auto&a:p){ typename L::Path q; for(auto&x:a) q.push_back({x.first,x.second}); r.push_back(q);} return r; }
struct LR{ using Paths=R::Paths; using Path=R::Path; }; struct LN{ using Paths=N::Paths; using Path=N::Path; };
template<class T> void hash(uint64_t&h,const T&ps){ auto m=[&](uint64_t v){ h=(h^v)*1099511628211ull; h^=h>>29; }; m(ps.size()); for(auto&p:ps){ m(p.size()); for(auto&x:p){ m(x.x()); m(x.y()); } } }
template<class T> void tree(uint64_t&h,const T&n){ hash(h,std::vector<std::decay_t<decltype(n.Contour)>>{n.Contour}); h=h*31+n.IsHole()+2*n.IsOpen(); for(auto*c:n.Childs) tree(h,*c); }
long long fails=0,cases=0,threw=0; double tr=0,tn=0;
#define RUN(NS,L,T,H) { auto A=conv<L>(a),B=conv<L>(b); auto t0=std::chrono::steady_clock::now(); try{ \
  if(op<8){ NS::Clipper c; if(op&4) c.StrictlySimple(true); if(coll) c.PreserveCollinear(true); c.AddPaths(A,NS::ptSubject,!open); c.AddPaths(B,NS::ptClip,true); auto f=(NS::PolyFillType)fill; \
     if(tr_||open){ NS::PolyTree t; bool ok=c.Execute((NS::ClipType)(op&3),t,f,f); tree(H,t); H=H*3+ok; } else { NS::Paths o; bool ok=c.Execute((NS::ClipType)(op&3),o,f,f); hash(H,o); H=H*3+ok; } } \
  else { NS::ClipperOffset o; o.MiterLimit=2; o.ArcTolerance=250; if(short_) o.ShortestEdgeLength=std::abs(delta*0.005); o.AddPaths(A,(NS::JoinType)(op-8),NS::etClosedPolygon); NS::Paths s; o.Execute(s,delta); hash(H,s);} }catch(std::exception&e){ H=H*7+1; threw++; } T+=std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count(); }
void test(const P&a,const P&b,int op,int fill,bool tr_,bool coll,bool open,double delta,bool short_){ uint64_t h1=1,h2=1; cases++;
  if(cases&1){ RUN(R,LR,tr,h1) RUN(N,LN,tn,h2) } else { RUN(N,LN,tn,h2) RUN(R,LR,tr,h1) }
  if(h1!=h2){ if(fails++<5) printf("DIFFERENT op %d fill %d tree %d coll %d open %d delta %g paths %zu %zu first %zu\n",op,fill,tr_,coll,open,delta,a.size(),b.size(),a.empty()?0:a[0].size()); } }
std::vector<P> slices(const char*f){ FILE*g=fopen(f,"rb"); std::vector<P> out; if(!g) return out; char hd[80]; uint32_t n; fread(hd,80,1,g); fread(&n,4,1,g); struct V{float x,y,z;}; std::vector<std::array<V,3>> t(n); float zmin=1e9,zmax=-1e9;
  for(auto&q:t){ float nn[3]; uint16_t at; fread(nn,12,1,g); fread(&q,36,1,g); fread(&at,2,1,g); for(auto&v:q){ zmin=std::min(zmin,v.z); zmax=std::max(zmax,v.z);} } fclose(g);
  float lh=0.2f; int L=(zmax-zmin)/lh; std::vector<std::vector<std::pair<std::pair<int64_t,int64_t>,std::pair<int64_t,int64_t>>>> seg(L);
  for(auto&q:t){ float a=std::min({q[0].z,q[1].z,q[2].z}),b=std::max({q[0].z,q[1].z,q[2].z}); for(int l=std::max(0,(int)((a-zmin)/lh-1));l<L;l++){ float z=zmin+(l+.5f)*lh+1.3e-5f; if(z>b) break; if(z<=a) continue; std::pair<int64_t,int64_t> in{0,0},ou{0,0}; bool i1=0,o1=0;
      for(int e=0;e<3;e++){ V u=q[e],v=q[(e+1)%3]; if((u.z<z)==(v.z<z)) continue; bool up=u.z<z; if(!up) std::swap(u,v); double s=(double(z)-u.z)/(double(v.z)-u.z); std::pair<int64_t,int64_t> p{llround((u.x+s*(v.x-u.x))*1e6),llround((u.y+s*(v.y-u.y))*1e6)}; if(up) ou=p,o1=1; else in=p,i1=1; }
      if(i1&&o1&&in!=ou) seg[l].push_back({in,ou}); } }
  for(auto&s:seg){ std::multimap<std::pair<int64_t,int64_t>,size_t> m; for(size_t i=0;i<s.size();i++) m.emplace(s[i].first,i); std::vector<char> used(s.size()); P p; for(size_t i=0;i<s.size();i++) if(!used[i]){ std::vector<std::pair<int64_t,int64_t>> c; size_t k=i; while(1){ used[k]=1; c.push_back(s[k].first); auto r=m.equal_range(s[k].second); bool f=0; for(auto it=r.first;it!=r.second;++it) if(!used[it->second]){k=it->second;f=1;break;} if(!f)break; } if(c.size()>2) p.push_back(c);} out.push_back(p);} return out; }
int main(int c,char**v){ int n=c>1?atoi(v[1]):20000; std::mt19937_64 g(c>2?atoi(v[2]):1); auto R1=[&](int64_t a,int64_t b){ return a+int64_t(g()%uint64_t(b-a+1)); };
  auto shape=[&](){ P p; int k=R1(0,5); for(int i=0;i<k;i++){ std::vector<std::pair<int64_t,int64_t>> q; int kind=R1(0,5); int64_t grid=std::array<int64_t,5>{1,1,1000,250000,1000000}[R1(0,4)]; int64_t cx=R1(-20,20)*1000000,cy=R1(-20,20)*1000000; auto sn=[&](double x){ return int64_t(std::llround(x/grid))*grid; };
      if(kind==0){ int m=R1(3,40); for(int j=0;j<m;j++) q.push_back({sn(cx+R1(-15000000,15000000)),sn(cy+R1(-15000000,15000000))}); }
      else if(kind<3){ int m=R1(3,300); double r=R1(1,15)*1e6,w=R1(0,30)/100.; for(int j=0;j<m;j++){ double a=2*M_PI*j/m,rr=r*(1+w*(R1(-100,100)/100.)); q.push_back({sn(cx+rr*cos(a)),sn(cy+rr*sin(a))}); } }
      else if(kind==3){ int64_t x=sn(cx),y=sn(cy),a=R1(1,8)*1000000,b=R1(1,8)*1000000; q={{x,y},{x+a,y},{x+a,y+b},{x,y+b}}; }
      else { int64_t x=sn(cx),y=sn(cy); int m=R1(2,20); for(int j=0;j<m;j++){ q.push_back({x,y}); x+=R1(0,3)*1000000; q.push_back({x,y}); y+=R1(-2,3)*1000000; } q.push_back({x,sn(cy)-1000000}); q.push_back({sn(cx),sn(cy)-1000000}); }
      if(R1(0,1)) std::reverse(q.begin(),q.end()); p.push_back(q); if(R1(0,5)==0) p.push_back(q); } return p; };
  for(int i=0;i<n;i++){ P a=shape(),b=R1(0,9)?shape():a; int op=R1(0,10); test(a,b,op,R1(0,3),R1(0,1),R1(0,7)==0,op<8&&R1(0,9)==0&&true,std::array<double,6>{-2e6,-4e5,-1e4,1e4,4e5,2e6}[R1(0,5)],R1(0,1)); }
  printf("random: %lld cases, %lld different, %lld with an error message (both), old %.2f s, new %.2f s\n",cases,fails,threw/2,tr,tn);
  if(c>3){ auto S=slices(v[3]); size_t pts=0; for(auto&s:S)for(auto&p:s)pts+=p.size(); printf("%zu layers, %zu points\n",S.size(),pts);
    auto part=[&](const char*nm,auto f){ tr=tn=0; for(int r=0;r<3;r++) for(size_t i=1;i<S.size();i++) f(i); printf("%-34s old %.3f s, new %.3f s  %.0f %%  different so far %lld\n",nm,tr/3,tn/3,100*tn/tr,fails); };
    P e; for(double d:{-2.1e5,2.1e5,-4.2e5,1.05e6}) for(int j:{10,9}) part(("offset "+std::to_string(d/1e6)+(j==10?" miter":" round")).c_str(),[&](size_t i){ test(S[i],e,j,0,0,0,0,d,1); });
    part("union nonzero",[&](size_t i){ test(S[i],e,1,1,1,0,0,0,0); }); part("union strict",[&](size_t i){ test(S[i],e,5,1,0,0,0,0,0); });
    part("difference with layer below",[&](size_t i){ test(S[i],S[i-1],2,1,1,0,0,0,0); }); part("intersection with layer below",[&](size_t i){ test(S[i],S[i-1],0,1,0,0,0,0,0); }); }
  return fails!=0; }
