#pragma once
// Included after Vertex, inside geo. The caller identifies a field character
// batch. No GL calls, engine pointers, persistent pose or asset data here.
namespace hd_model_geometry {
constexpr size_t max_vertices=12288;
struct Vec {
    float x,y,z;
    Vec operator+(Vec b)const{return {x+b.x,y+b.y,z+b.z};}
    Vec operator-(Vec b)const{return {x-b.x,y-b.y,z-b.z};}
    Vec operator*(float t)const{return {x*t,y*t,z*t};}
};
static float dot(Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static Vec unit(Vec a){const float d=dot(a,a);return d>1e-14f?a*(1.f/std::sqrt(d)):Vec{};}
static Vec cross(Vec a,Vec b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
static float area(const Vertex& a,const Vertex& b,const Vertex& c){
    return (b.p[0]-a.p[0])*(c.p[1]-a.p[1])-(b.p[1]-a.p[1])*(c.p[0]-a.p[0]);
}
static float length2(const Vertex& a,const Vertex& b){
    const float x=b.p[0]-a.p[0],y=b.p[1]-a.p[1];return x*x+y*y;
}
static unsigned next(unsigned i){return i%3==2?i-2:i+1;}
struct Corner {
    unsigned point,edge;
    int partner;
    Vec eye,normal,face;
    float radius,dx,dy;
};
// Separate texture coordinates, colour and normal at a seam, but only one
// position for both sides of an edge. Never weld nearby vertices by distance.
static unsigned position_hash(const Vertex& v){
    unsigned h=0;
    for(float x:v.p){
        unsigned bits=0;if(x!=0)memcpy(&bits,&x,sizeof(bits)); // +0 and -0
        h=(h^bits)*16777619u;
    }
    return h;
}
// Reuse a flat table on the render thread. Stop on excessive collisions
// instead of spending an unbounded amount of a frame on one batch.
template<class Same>static int intern(std::vector<uint16_t>& table,unsigned h,unsigned i,Same same){
    h^=h>>16;h*=0x7feb352du;h^=h>>15;
    for(unsigned j=0;j<48;++j){
        auto& entry=table[(h+j)&(table.size()-1)];
        if(!entry){entry=uint16_t(i+1);return int(i);}
        if(same(entry-1))return entry-1;
    }
    return -1;
}
static bool valid(const Vertex& v){
    if(!(std::abs(v.p[0])<=4096&&std::abs(v.p[1])<=4096&&v.p[2]>=0&&v.p[2]<=1&&
         v.p[3]>1e-8f&&v.p[3]<.1f))return false;
    for(float x:v.c)if(!(std::abs(x)<=1e6f))return false;
    for(float x:v.n)if(!(std::abs(x)<=1e6f))return false;
    for(const auto& uv:v.uv)for(float x:uv)if(!(std::abs(x)<=1e6f))return false;
    return true;
}
// The game already projected XY and supplies reciprocal W. The notional
// focal length below only estimates local curvature. Keep the native
// projection, depth, and original positions at all the original corners.
constexpr float focal=320.f;
static void bend(Corner& edge,const Corner& a,const Corner& b,const Vertex& u,const Vertex& v,
                 float radius,float crease){
    const Vec d=b.eye-a.eye;
    const float x=(u.p[3]/(u.p[3]+v.p[3])),y=1.f-x;
    // Cubic Hermite interpolation, tangents projected onto the local planes.
    // Choose the parameter at the screen midpoint, accounting for perspective.
    const Vec offset=(b.normal*(y*dot(d,b.normal))-a.normal*(x*dot(d,a.normal)))*(x*y);
    const float z=a.eye.z*x+b.eye.z*y+offset.z;
    if(!(z>0&&radius>0))return;
    const float dx=(focal*offset.x-((u.p[0]+v.p[0])*.5f-320.f)*offset.z)/z;
    const float dy=(focal*offset.y-((u.p[1]+v.p[1])*.5f-240.f)*offset.z)/z;
    const float scale=crease*radius/std::sqrt(radius*radius+dx*dx+dy*dy);
    edge.dx=dx*scale;edge.dy=dy*scale;
}
static Vertex midpoint(const Vertex& a,const Vertex& b,const Corner& e){
    Vertex m;
    for(int k=0;k<4;++k)m.p[k]=(a.p[k]+b.p[k])*.5f;
    m.p[0]+=e.dx;m.p[1]+=e.dy;
    // Linear in screen space for Z and RHW. Keep perspective-correct
    // attributes on each side, including auxiliary texture units.
    const float inv=1.f/(a.p[3]+b.p[3]);
    auto blend=[&](float x,float y){return x==y?x:(x*a.p[3]+y*b.p[3])*inv;};
    for(int k=0;k<4;++k){
        m.c[k]=blend(a.c[k],b.c[k]);
        for(int j=0;j<4;++j)m.uv[j][k]=blend(a.uv[j][k],b.uv[j][k]);
    }
    for(int k=0;k<3;++k)m.n[k]=blend(a.n[k],b.n[k]);
    return m;
}
// Input is a deindexed triangle list. Only use out on success (4x count).
// The source remains the fallback for unsupported layouts or unsafe topology.
static bool refine(const Vertex* in,size_t count,std::vector<Vertex>& out){
    if(!in||count<6||count%3||count>max_vertices)return false;
    if(uintptr_t(in)-uintptr_t(out.data())<out.size()*sizeof(Vertex))return false;
    static std::vector<Corner> corners;
    static std::vector<uint16_t> table;
    size_t slots=16;while(slots<count*2)slots*=2;
    corners.assign(count,{});table.assign(slots,0);
    for(unsigned i=0;i<count;++i){
        if(!valid(in[i]))return false;
        const auto& p=in[i].p;
        const int id=intern(table,position_hash(in[i]),i,[&](unsigned j){
            return std::equal(p,p+4,in[j].p);
        });
        if(id<0)return false;
        auto& c=corners[i];c.point=unsigned(id);
        if(c.point==i){
            const float w=in[0].p[3]/p[3];
            if(w<.0625f||w>16)return false;
            c.eye=Vec{p[0]-320.f,p[1]-240.f,focal}*w;
        }
    }
    std::fill(table.begin(),table.end(),0);
    for(unsigned i=0;i<count;i+=3){
        auto& a=corners[corners[i].point];auto& b=corners[corners[i+1].point];auto& c=corners[corners[i+2].point];
        const auto& u=in[i];const auto& v=in[i+1];const auto& w=in[i+2];
        const float longest=std::max({length2(u,v),length2(v,w),length2(w,u),1e-8f});
        // Limit displacement by the shortest altitude of BOTH adjacent
        // faces. This fades smoothly to zero at a nearly edge-on triangle.
        const float altitude=std::abs(area(u,v,w))/std::sqrt(longest);
        const float radius=(longest>400*400||altitude<.05f)?0.f:std::min(.8f,.10f*altitude);
        const Vec n=radius>0?unit(cross(b.eye-a.eye,c.eye-a.eye)):Vec{};
        a.normal=a.normal+n;b.normal=b.normal+n;c.normal=c.normal+n;
        for(unsigned k=i;k<i+3;++k){
            auto& e=corners[k];e.face=n;e.radius=radius;
            const unsigned x=e.point,y=corners[next(k)].point;
            const unsigned key=(std::min(x,y)<<16)|std::max(x,y);
            const int id=intern(table,key,k,[&](unsigned j){
                const unsigned p=corners[j].point,q=corners[next(j)].point;
                return (p==x&&q==y)||(p==y&&q==x);
            });
            if(id<0)return false;
            e.edge=unsigned(id);
            auto& first=corners[id];
            if(e.edge==k)first.partner=-1;
            else if(first.partner==-1&&first.point!=x)first.partner=int(k);
            else first.partner=-2; // nonmanifold or inconsistent winding
        }
    }
    for(auto& c:corners)if(&corners[c.point]==&c)c.normal=unit(c.normal);
    bool changed=false;
    for(unsigned i=0;i<count;++i){
        auto& e=corners[i];
        if(e.edge!=i||e.partner<0)continue; // open edge may meet another draw
        const auto& other=corners[e.partner];
        const float cosine=dot(e.face,other.face);
        if(cosine<=.2f)continue; // keep hard creases
        const auto& a=corners[e.point];const auto& b=corners[corners[next(i)].point];
        if(dot(a.normal,e.face)<=0||dot(b.normal,e.face)<=0||
           dot(a.normal,other.face)<=0||dot(b.normal,other.face)<=0)continue;
        bend(e,a,b,in[i],in[next(i)],std::min(e.radius,other.radius),std::min(1.f,(cosine-.2f)*4));
        changed|=e.dx*e.dx+e.dy*e.dy>.0001f;
    }
    if(!changed)return false;
    out.resize(count*4);
    for(unsigned i=0;i<count;i+=3){
        const auto& a=in[i];const auto& b=in[i+1];const auto& c=in[i+2];
        auto* dst=out.data()+4*i;
        if(corners[i].radius==0){
            // Never split a sliver into back-facing fragments. Its three
            // neighbours already share straight edges with this face.
            dst[0]=a;dst[1]=b;dst[2]=c;std::fill(dst+3,dst+12,c);
            continue;
        }
        const Vertex ab=midpoint(a,b,corners[corners[i].edge]);
        const Vertex bc=midpoint(b,c,corners[corners[i+1].edge]);
        const Vertex ca=midpoint(c,a,corners[corners[i+2].edge]);
        dst[0]=a;dst[1]=ab;dst[2]=ca;dst[3]=ab;dst[4]=b;dst[5]=bc;
        dst[6]=ca;dst[7]=bc;dst[8]=c;dst[9]=ab;dst[10]=bc;dst[11]=ca;
        // Keep the parent's culling, even for almost collapsed triangles.
        const float sign=area(a,b,c);
        for(int j=0;j<12;j+=3){
            const float child=area(dst[j],dst[j+1],dst[j+2]);
            if(sign==0?child!=0:sign*child<=0)return false;
        }
    }
    return true;
}
} // namespace hd_model_geometry
