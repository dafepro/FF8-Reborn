#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <vector>

// Same projected format as the captured Vertex in geometry.cpp. The test
// operates on an analytic surface with discontinuous, synthetic UV charts.
struct Vertex {float p[4],c[4],uv[4][4],n[3];};
#include "../src/hd_model_geometry.h"
namespace mesh=hd_model_geometry;
static Vertex surface(float longitude,float latitude){
    const float x=120*std::sin(longitude)*std::cos(latitude),y=120*std::sin(latitude);
    const float z=500-120*std::cos(longitude)*std::cos(latitude);
    Vertex v{};
    v.p[0]=320+320*x/z;v.p[1]=240+320*y/z;v.p[2]=z/1000;v.p[3]=1/z;
    for(int i=0;i<4;++i){
        v.c[i]=(i+1)*.1f+y*.001f;
        for(int j=0;j<4;++j)v.uv[i][j]=(j+1)*latitude+(i+1)*longitude;
    }
    v.n[0]=x/120;v.n[1]=y/120;v.n[2]=(z-500)/120;
    return v;
}
static std::vector<Vertex> shell(int level=1,float turn=0){
    std::vector<Vertex> vertices;
    const float lon=.21f/level,lat=.24f/level;
    for(int i=0;i<14*level;++i)for(int j=-3*level;j<3*level;++j){
        const auto a=surface(turn+i*lon,j*lat),b=surface(turn+i*lon,(j+1)*lat);
        auto c=surface(turn+(i+1)*lon,j*lat),d=surface(turn+(i+1)*lon,(j+1)*lat);
        vertices.insert(vertices.end(),{a,b,c});
        auto seam=b;
        seam.uv[0][0]+=4;c.uv[0][0]+=4;
        vertices.insert(vertices.end(),{c,seam,d});
    }
    return vertices;
}
static void verify(const std::vector<Vertex>& in,const std::vector<Vertex>& out){
    assert(out.size()==4*in.size());
    unsigned moved=0,silhouette=0;
    for(unsigned i=0;i<in.size();i+=3){
        const auto* s=in.data()+i;const auto* t=out.data()+4*i;
        const float sign=mesh::area(s[0],s[1],s[2]);
        for(int j=0;j<12;j+=3)assert(sign*mesh::area(t[j],t[j+1],t[j+2])>0);
        for(int k=0;k<3;++k){
            const auto& a=s[k];const auto& b=s[(k+1)%3];const auto& m=t[9+k];
            assert(!memcmp(&a,t+4*k,sizeof(Vertex)));
            const float dx=m.p[0]-(a.p[0]+b.p[0])*.5f,dy=m.p[1]-(a.p[1]+b.p[1])*.5f;
            const bool bent=dx*dx+dy*dy>.0001f;
            assert(dx*dx+dy*dy<=.6401f);
            moved+=bent;
            for(int j=2;j<4;++j)assert(m.p[j]==.5f*(a.p[j]+b.p[j]));
            auto matches=[&](float actual,float x,float y){
                const double u=double(a.p[3])/(a.p[3]+b.p[3]);
                assert(std::abs(actual-(u*x+(1-u)*y))<.00001);
            };
            for(int j=0;j<4;++j){
                matches(m.c[j],a.c[j],b.c[j]);
                for(int n=0;n<4;++n)matches(m.uv[n][j],a.uv[n][j],b.uv[n][j]);
            }
            for(int j=0;j<3;++j)matches(m.n[j],a.n[j],b.n[j]);
            bool shared=false;
            for(unsigned h=0;h<in.size();++h){
                if(memcmp(in[h].p,b.p,sizeof(b.p))||memcmp(in[mesh::next(h)].p,a.p,sizeof(a.p)))continue;
                const unsigned base=h-h%3;
                assert(!memcmp(m.p,out[4*base+9+h%3].p,sizeof(m.p)));
                const float other=mesh::area(in[base],in[base+1],in[base+2]);
                if(bent&&sign*other<0)++silhouette;
                shared=true;
            }
            if(!shared)assert(dx==0&&dy==0);
        }
    }
    assert(moved>100&&silhouette>0);
}
static void benchmark(){
    const auto input=shell(3);
    std::vector<Vertex> out;
    using Clock=std::chrono::steady_clock;
    constexpr int passes=240;
    std::vector<double> times;
    for(int i=-8;i<passes;++i){
        const auto start=Clock::now();
        if(!mesh::refine(input.data(),input.size(),out)){assert(false);return;}
        if(i>=0)times.push_back(std::chrono::duration<double,std::milli>(Clock::now()-start).count());
    }
    std::sort(times.begin(),times.end());
    printf("Mesh %u -> %u vertices, %d CPU passes, p50 %.3f ms, p95 %.3f ms\n",
           unsigned(input.size()),unsigned(out.size()),passes,times[passes/2],times[passes*95/100]);
}
int main(int argc,char** argv){
    const auto input=shell();
    auto source=input;
    std::vector<Vertex> out;
    assert(mesh::refine(source.data(),source.size(),out));
    verify(input,out);
    assert(!memcmp(input.data(),source.data(),input.size()*sizeof(Vertex)));
    const auto result=out;
    const auto storage=out.data();
    assert(mesh::refine(input.data(),input.size(),out)&&out.data()==storage);
    assert(!memcmp(result.data(),out.data(),result.size()*sizeof(Vertex)));
    // Face winding is a property of the original draw, including when mirrored.
    for(auto& v:source)v.p[0]=640-v.p[0];
    assert(mesh::refine(source.data(),source.size(),out));
    verify(source,out);
    assert(!mesh::refine(nullptr,6,out)&&!mesh::refine(input.data(),7,out));
    assert(!mesh::refine(input.data(),mesh::max_vertices+3,out));
    assert(!mesh::refine(out.data(),out.size(),out));
    assert(!mesh::refine(input.data(),3,out));
    for(float w:{0.f,-1.f,1.f,1.f/3,std::numeric_limits<float>::infinity()}){
        source=input;source[1].p[3]=w;assert(!mesh::refine(source.data(),source.size(),out));
    }
    source=input;source[4].uv[2][3]=std::numeric_limits<float>::quiet_NaN();
    assert(!mesh::refine(source.data(),source.size(),out));
    source=input;for(auto& v:source)v.p[3]=.002f;
    assert(!mesh::refine(source.data(),source.size(),out)); // flat
    // Three copies of the same edge are ambiguous. Keep it straight while
    // still refining well-formed regions of the batch.
    source=input;source.insert(source.end(),input.begin(),input.begin()+3);
    assert(mesh::refine(source.data(),source.size(),out));
    for(int j=0;j<2;++j)assert(out[10].p[j]==(input[1].p[j]+input[2].p[j])*.5f);
    // Unusually long, thin and collapsed faces keep their original culling
    // locally, without disabling refinement on the rest of the mesh.
    for(float x:{0.f,.0001f,1000.f}){
        source=input;source[0]=input[1];source[0].p[0]+=x;
        assert(mesh::refine(source.data(),source.size(),out));
        assert(!memcmp(out.data(),source.data(),3*sizeof(Vertex)));
        for(int k=3;k<12;++k)assert(!memcmp(&out[k],&source[2],sizeof(Vertex)));
        for(int j=0;j<2;++j)assert(out[12+9].p[j]==(input[1].p[j]+input[2].p[j])*.5f);
    }
    // Turn through the silhouette and edge-on poses. No isolated sliver
    // should make an entire frame switch back to the native model.
    for(int frame=0;frame<180;++frame){
        source=shell(1,frame*6.2831853f/180);
        assert(mesh::refine(source.data(),source.size(),out));
        for(size_t i=0;i<source.size();i+=3){
            const float sign=mesh::area(source[i],source[i+1],source[i+2]);
            for(int k=0;k<12;k+=3){
                const auto* v=out.data()+4*i+k;
                assert(sign*mesh::area(v[0],v[1],v[2])>=0);
            }
        }
    }
    if(argc>1&&strcmp(argv[1],"--benchmark")==0)benchmark();
    puts("Projected mesh subdivision, mirrored culling, silhouette edges, UV seams and native fallbacks passed.");
}
