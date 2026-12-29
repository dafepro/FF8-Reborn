#define GEO_TEST
#undef NDEBUG
#include "../src/geometry.cpp"
#include <cassert>

using namespace geo;
namespace hd=hd_field_models;
namespace pick=hd_model_picker;
namespace tex=texture_dump;

static Op sample(GLint texture){
    Op op{};
    op.mode=GL_TRIANGLES;op.target=2;
    op.state.projection[0]=2.f/640;
    op.state.texture[0].id=texture;
    for(int i=0;i<4;++i)op.state.texture[0].matrix[i*5]=1;
    auto vertex=[](int x,int y){
        Vertex v{};
        const float a=x*.19f,b=y*.19f,z=500.f-120.f*std::cos(a)*std::cos(b);
        v.p[0]=320.f+320.f*120.f*std::sin(a)*std::cos(b)/z;
        v.p[1]=240.f+320.f*120.f*std::sin(b)/z;
        v.p[2]=z/1000.f;v.p[3]=1.f/z;
        v.uv[0][0]=.25f+x*.05f;v.uv[0][1]=.5f+y*.1f;v.uv[0][3]=1;
        std::fill_n(v.c,4,1.f);
        return v;
    };
    for(int y=-4;y<4;++y)for(int x=-4;x<4;++x){
        auto a=vertex(x,y),b=vertex(x+1,y),c=vertex(x,y+1),d=vertex(x+1,y+1);
        op.vertices.insert(op.vertices.end(),{a,b,c,c,b,d});
    }
    return op;
}

int main(){
    constexpr uint64_t key=0xA112233445566778ULL,npc=0x97B5B4;
    std::vector<Vertex> scratch;
    current.mode=1;loaded=true;
    tex::hd_pieces[71]={{0,0,256,512,GL_RGBA,{},key,512,512}};
    tex::hd_pieces[72]={{0,0,256,512,GL_RGBA,{},npc,512,512}};
    auto source=sample(71);
    const auto n=source.vertices.size();
    auto eligible=[&]{return hd::candidate(GL_TRIANGLES,GLsizei(n));};
    assert(!eligible());
    retro_panel::open=true;retro_panel::row=retro_panel::HDModels;
    assert(eligible());
    assert(!hd::prepare(source,MAX_VERTICES,scratch));
    assert(pick::next.count==1&&pick::next.keys[0]==key);
    hd::finish(current);
    assert(pick::visible.index(key)==0);
    pick::chosen=key;display_settings.hd_models=true;
    auto preview=source;
    assert(hd::prepare(preview,MAX_VERTICES,scratch)&&preview.vertices[0].c[0]<1);
    hd::finish(current);
    retro_panel::open=false;

    for(int mode:{0,2,3,6,3003,-1}){current.mode=mode;assert(!eligible());}
    current.mode=1;
    current.field_movie=true;assert(!eligible());current.field_movie=false;
    current.menu_edge=1;assert(!eligible());current.menu_edge=0;
    current.opening=Frame::Opening::save_menu;assert(!eligible());current.opening=Frame::Opening::none;
    assert(!hd::candidate(GL_TRIANGLE_STRIP,96)&&!hd::candidate(GL_TRIANGLES,6));
    assert(eligible());
    auto npc_draw=sample(72),resolved=source;
    assert(!hd::prepare(npc_draw,MAX_VERTICES,scratch));
    assert(hd::prepare(resolved,MAX_VERTICES,scratch));
    assert(resolved.vertices.size()==4*n&&resolved.vertices[0].c[0]==1);
    assert(npc_draw.vertices.size()==n&&npc_draw.vertices[0].c[0]==1);
    auto limited=source;
    assert(!hd::prepare(limited,4*n-1,scratch)&&limited.vertices.size()==n);
    hd::spent=hd::frame_budget;
    assert(!hd::prepare(limited,MAX_VERTICES,scratch));
    hd::finish(current);assert(hd::spent==0);
    assert(pick::visible.count==2&&pick::cycle(-1)==npc&&pick::cycle(1)==npc);

    // New texture name, same material. Reused name, different material.
    tex::hd_pieces[85]=tex::hd_pieces[71];
    tex::hd_pieces[71]=tex::hd_pieces[72];
    assert(!hd::prepare(source,MAX_VERTICES,scratch));
    auto renamed=sample(85);
    assert(hd::prepare(renamed,MAX_VERTICES,scratch));
    auto flat=sample(85);
    for(auto& v:flat.vertices)v.p[3]=.001f;
    assert(!hd::material(flat));
    // Split the same GL atlas between two characters. A draw spanning
    // both parts or touching an unrecognized patch has no safe owner.
    auto crossing=sample(85);crossing.vertices[8].uv[0][0]=.6f;
    assert(!hd::material(crossing));
    auto shifted=sample(85);shifted.state.texture[0].matrix[12]=.5f;
    assert(!hd::material(shifted));
    tex::hd_pieces[85].push_back({256,0,256,512,GL_RGBA,{},npc});
    assert(tex::hd_doubled.empty());
    assert(hd::material(shifted)==npc);
    auto atlas=sample(85);assert(hd::material(atlas)==key);
    for(auto& v:atlas.vertices)v.uv[0][0]+=.5f;
    assert(hd::material(atlas)==npc);
    for(int i=0;i<3;++i)atlas.vertices[i].uv[0][0]-=.5f;
    assert(!hd::material(atlas));
    tex::forget_part(85);assert(!hd::material(atlas));
    current.mode=2;hd::finish(current);
    assert(!pick::visible.count&&pick::chosen==key);
    puts("HD field model selection, material isolation, native fallback, picker and vertex budget passed.");
}
