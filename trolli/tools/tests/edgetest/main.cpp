// Trolli Slicer: compares the simplification of a mesh (seam) and the neighbours of its triangles with how they were before 0.5.3:
// sdkcheck/runtest.sh <source> edgetest trolli/tools/tests/edgetest/{main,old}.cpp src/libslic3r/{ShortEdgeCollapse,NormalUtils,TriangleMesh}.cpp
#include "libslic3r/ShortEdgeCollapse.hpp"
#include "libslic3r/TriangleMesh.hpp"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <random>
#include <tbb/global_control.h>
namespace Slic3r { void old_collapse(indexed_triangle_set &, size_t); }
using namespace Slic3r;
static double now(){ return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
// a bumpy ball of about n triangles; kind 1: with holes, 2: some triangles turned or doubled, 3: degenerate ones
static indexed_triangle_set ball(int n, int kind, unsigned seed){
  std::mt19937 r(seed); indexed_triangle_set m; int w=std::max(4,(int)std::sqrt(n)), h=std::max(3,w/2); float size=5+r()%80;
  for(int j=0;j<=h;++j)for(int i=0;i<w;++i){ double a=2*M_PI*i/w,b=M_PI*j/h; double q=size*(1+0.1*sin(7*a)*sin(5*b)+0.0003*(r()%10)); m.vertices.emplace_back(q*sin(b)*cos(a),q*sin(b)*sin(a),q*cos(b)); }
  for(int j=0;j<h;++j)for(int i=0;i<w;++i){ int a=j*w+i,b=j*w+(i+1)%w,c=a+w,d=b+w; m.indices.emplace_back(a,c,b); m.indices.emplace_back(b,c,d); }
  if(kind==1){ std::vector<Vec3i32> k; for(auto&t:m.indices) if(r()%50) k.push_back(t); m.indices=k; }
  if(kind==2) for(int i=0;i<n/40;++i){ auto t=m.indices[r()%m.indices.size()]; if(r()%2) std::swap(t[0],t[1]); m.indices.push_back(t);}
  if(kind==3) for(int i=0;i<n/40;++i){ auto&t=m.indices[r()%m.indices.size()]; t[r()%3]=t[r()%3]; }
  return m; }
static bool same(const indexed_triangle_set&a,const indexed_triangle_set&b){ return a.vertices.size()==b.vertices.size()&&a.indices.size()==b.indices.size()&&!memcmp(a.vertices.data(),b.vertices.data(),12*a.vertices.size())&&!memcmp(a.indices.data(),b.indices.data(),12*a.indices.size()); }
namespace Slic3r {
std::vector<Vec3i32> old_neighbors(const indexed_triangle_set &its)
{
    const std::vector<stl_triangle_vertex_indices> &indices = its.indices;

    if (indices.empty()) return {};

    assert(! its.vertices.empty());

    auto               vertex_triangles = VertexFaceIndex{its};
    static constexpr int no_value         = -1;
    std::vector<Vec3i32> neighbors(indices.size(),
                                 Vec3i32(no_value, no_value, no_value));

    //for (int face_idx = 0; face_idx < indices.size(); face_idx++) {
    auto one =
        [&neighbors, &indices, &vertex_triangles] (size_t face_idx)
        {
            Vec3i32& neighbor = neighbors[face_idx];
            const stl_triangle_vertex_indices & triangle_indices = indices[face_idx];
            for (int edge_index = 0; edge_index < 3; ++edge_index) {
                // check if done
                int& neighbor_edge = neighbor[edge_index];
                if (neighbor_edge != no_value)
                    // This edge already has a neighbor assigned.
                    continue;
                Vec2i32 edge_indices = its_triangle_edge(triangle_indices, edge_index);
                // IMPROVE: use same vector for 2 sides of triangle
                for (const size_t other_face : vertex_triangles[edge_indices[0]]) {
                    if (other_face <= face_idx) continue;
                    const stl_triangle_vertex_indices &face_indices = indices[other_face];
                    int vertex_index = its_triangle_vertex_index(face_indices, edge_indices[1]);
                    // NOT Contain second vertex?
                    if (vertex_index < 0) continue;
                    // Has NOT oposite direction?
                    if (edge_indices[0] != face_indices[(vertex_index + 1) % 3]) continue;
                    //BBS: if this neighbor has already marked before, skip it
                    if (neighbors[other_face][vertex_index] != no_value)
                        continue;
                    //BBS: the same triangle with opposite direction, also treat it as open edges
                    //if (its_triangle_vertex_the_same(face_indices, triangle_indices))
                    //    continue;
                    neighbor_edge = other_face;
                    neighbors[other_face][vertex_index] = face_idx;
                    break;
                }
            }
        };
    for (size_t i = 0; i < indices.size(); ++i) one(i);

    return neighbors;
}

}
int main(int argc,char**argv){
  { int n[4]={},bad[4]={}; for(unsigned s=0;s<2000;++s){ std::mt19937 r(s); auto a=ball(20+r()%20000,s%4,s); ++n[s%4]; bad[s%4]+= its_face_edge_ids(a)!=its_face_edge_ids(a,std::vector<bool>(a.indices.size(),true)); } for(int k=0;k<4;++k) printf("edge numbers, kind %d: %d meshes, different %d\n",k,n[k],bad[k]);
    auto m=ball(3400000,0,1); std::vector<bool> all(m.indices.size(),true); for(int c:{1,8}){ tbb::global_control g(tbb::global_control::max_allowed_parallelism,c); double o=1e9,w=1e9; for(int k=0;k<3;++k){ double t=now(); auto x=its_face_edge_ids(m,all); o=std::min(o,now()-t); t=now(); auto y=its_face_edge_ids(m); w=std::min(w,now()-t); if(x!=y) puts("DIFFERENT"); } printf("edge numbers, %d cores: %.3f -> %.3f s\n",c,o,w); } }
  { int n[4]={},bad[4]={}; for(unsigned s=0;s<2000;++s){ std::mt19937 r(s); auto a=ball(20+r()%20000,s%4,s); if(s%8==6){ for(int k=0;k<20;++k){auto&t=a.indices[r()%a.indices.size()]; t[r()%3]=t[r()%3];} } auto o=old_neighbors(a); ++n[s%4]; bad[s%4]+= o!=its_face_neighbors_par(a) || o!=its_face_neighbors(a); } for(int k=0;k<4;++k) printf("neighbours, kind %d: %d meshes, different %d\n",k,n[k],bad[k]); }
  for(int threads:{8,1}){ tbb::global_control g(tbb::global_control::max_allowed_parallelism,threads); int n[4]={},self[4]={},bad[4]={};
   for(unsigned s=0;s<400;++s){ std::mt19937 r(s); auto a=ball(200+r()%60000,s%4,s),b=a,c=a; size_t target=50+r()%20000; old_collapse(a,target); old_collapse(c,target); its_short_edge_collpase(b,target); ++n[s%4]; self[s%4]+=!same(a,c); bad[s%4]+=!same(a,b);}
   for(int k=0;k<4;++k) printf("%d threads, kind %d: %d meshes, old/old different %d, old/new different %d\n",threads,k,n[k],self[k],bad[k]); }
  for(int cores:{1,8}) for(int n:{800000,3400000}){ tbb::global_control g(tbb::global_control::max_allowed_parallelism,cores); double o=1e9,w=1e9; bool ok=true; auto m=ball(n,0,1);
    for(int k=0;k<3;++k){ auto a=m,b=m; double t=now(); old_collapse(a,16000); o=std::min(o,now()-t); t=now(); its_short_edge_collpase(b,16000); w=std::min(w,now()-t); ok&=same(a,b);} 
    printf("%d cores, %zu triangles: %.3f -> %.3f s, %zu left, %s\n",cores,m.indices.size(),o,w,(size_t)0,ok?"same":"DIFFERENT"); }
}
