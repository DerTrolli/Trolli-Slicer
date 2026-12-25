// Runs the real LocalZGradient (cut out of GCode.cpp together with its base PathHeights) over random walls through a leaning gradient.
#include "libslic3r/Print.hpp"
#include "libslic3r/ClipperUtils.hpp"
#include "libslic3r/MixedGradient.hpp"
#include <random>
#include <cstdio>
#include <optional>
using namespace Slic3r;
#include "/work/check/gradient_struct.inc"
int main(){
  std::mt19937 rng(7); auto U=[&](double a,double b){return std::uniform_real_distribution<double>(a,b)(rng);};
  long bad=0,segs=0,pieces_total=0,crumbs=0,stepped=0; double worst=0,worst_sum=0;
  for(int run=0;run<400;++run){
    MixedGradient::GradientCourse c; int n=2+run%3; for(int i=0;i<n;++i)c.stops.push_back(i+1);
    c.repeating=c.circular=run%2; c.length_mm=U(6,120); double a=U(0,6.28),tilt=U(0.2,1.5); c.dir={cos(a)*sin(tilt),sin(a)*sin(tilt),cos(tilt)}; c.origin_mm=c.repeating?0:-c.length_mm/2;
    const double h=0.2,z0=3.0; MixedGradient::PassLimits lim(h,0.04,0.16); double th=MixedGradient::layer_threshold(run);
    MixedGradient::PassSurface s(c,z0+h/2,z0,h,lim,MixedGradient::pure_share(h,lim,th));
    if(s.steepness()>MixedGradient::MAX_PASS_SLOPE) continue;
    ExPolygons area{ExPolygon(Polygon(Points{Point::new_scale(-60,-60),Point::new_scale(60,-60),Point::new_scale(60,60),Point::new_scale(-60,60)}))};
    SubLayerPlan lo,up; for(auto*p:{&lo,&up}){p->painted_masks_by_extruder={area};p->gradient_regions.push_back({area,s});p->flow_height=h/2;p->print_z=p==&lo?z0+h/2:z0+h;} lo.gradient_lower=true;
    LocalZGradient L(lo,0.,z0+h),T(up,0.,z0+h);
    for(int k=0;k<60;++k){
      double len=k%3==0?U(0.01,0.4):U(1,45),d=U(0,6.28),x=U(-20,20),y=U(-20,20); Point A=Point::new_scale(x,y),B=Point::new_scale(x+len*cos(d),y+len*sin(d)); if(A==B)continue;
      std::vector<LocalZGradient::Piece> pl,pt; L.subdivide(A,B,pl); T.subdivide(A,B,pt); ++segs; pieces_total+=pt.size();
      if(pl.back().t!=1.||pt.back().t!=1.)++bad;
      Vec2d a0=unscale(A),ab=unscale(B)-a0; double L0=ab.norm();
      // printed volume (height x length) against a fine sum of the surface
      auto fine=[&](bool lower){double v=0;const int N=20000;for(int i=0;i<N;++i){Vec2d p=a0+(i+.5)/N*ab;v+=lower?s.bottom_height(p.x(),p.y()):h-s.upper_floor(p.x(),p.y());}return v/N*L0;};
      auto sum=[&](std::vector<LocalZGradient::Piece>&v){double r=0,t=0;for(auto&p:v){r+=(p.t-t)*p.flow_height*L0;t=p.t;}return r;};
      if(run%8==0){double e1=std::abs(fine(true)-sum(pl)),e2=std::abs(fine(false)-sum(pt)); worst=std::max({worst,e1,e2});}
      double t=0; bool st=false; for(auto&p:pt){ if(!(p.t>t))++bad; if((p.t-t)*L0<0.005&&pt.size()>1)++crumbs; Vec2d m=a0+.5*(t+p.t)*ab; double want=h-s.upper_floor(m.x(),m.y()); worst_sum=std::max(worst_sum,std::abs(want-p.flow_height)); if(std::abs(p.z-(z0+h))>1e-9)++bad; st|=p.flow_height>0.199; t=p.t;} stepped+=st;
      for(auto&p:pl) if(p.z<z0+0.04-1e-9||p.z>z0+0.16+1e-9)++bad;
    }}
  printf("height calculation: %ld lines, %ld pieces, %ld with a full-height part, wrong %ld, pieces under 0.005 mm %ld, worst volume error %.6f mm2, worst middle-height error %.5f mm\n",segs,pieces_total,stepped,bad,crumbs,worst,worst_sum);
  return bad!=0; }
