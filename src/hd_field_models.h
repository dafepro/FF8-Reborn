#pragma once
// Runs only on the renderer thread. Capture the mod's selection at draw time,
// before the engine can recycle this texture name for the next character.
namespace hd_field_models {
struct Stats {
    unsigned matched=0,layout=0,atlas=0,materials=0,draws=0,vertices=0,skipped=0;
    double seconds=0;
};
static Stats totals,window;
static size_t spent=0;
static constexpr size_t frame_budget=16384;
static bool picking(){
    return retro_panel::is_open()&&retro_panel::selected()==retro_panel::HDModels;
}
static bool field(const Frame& f){
    return f.mode==1&&f.layout()==1&&!f.menu_edge&&!f.field_movie&&f.opening==Frame::Opening::none;
}
static bool candidate(GLenum mode,GLsizei count){
    return mode==GL_TRIANGLES&&count>=12&&count%3==0&&size_t(count)<=hd_model_geometry::max_vertices&&
           (display_settings.hd_models||picking())&&enabled&&loaded&&!inside&&field(current)&&
           !texture_dump::hd_pieces.empty();
}
// A page with several parts needs UV evidence. Avoid claiming a mixed draw
// or a neighbouring character's part when the texture is an atlas.
static uint64_t material(const Op& op,bool* projected=nullptr){
    using namespace texture_dump;
    if(op.mode!=GL_TRIANGLES||op.clear||!op.target||op.vertices.size()<12||op.vertices.size()%3||
       !(std::abs(op.state.projection[0]-2.f/640)<.00001f))return 0;
    const GLint id=op.state.texture[0].id;
    const auto page=hd_pieces.find(id);
    if(id<=0||page==hd_pieces.end()||page->second.empty())return 0;
    float low=1,high=0;
    for(const auto& v:op.vertices){
        const float w=v.p[3];
        if(!(w>1e-8f&&w<.1f))return 0;
        low=std::min(w,low);high=std::max(w,high);
    }
    if(high-low<1e-9f)return 0;
    if(projected)*projected=true;
    const auto& parts=page->second;
    const int w=parts.front().atlas_w,h=parts.front().atlas_h;
    if(w<=0||h<=0||parts.size()>32)return 0;
    if(parts.size()==1){
        const auto& p=parts.front();
        if(!p.x&&!p.y&&w==p.w&&h==p.h)return p.key;
    }
    // Even a page with one known piece can contain other characters.
    // Evaluate transformed UV bounds against the original atlas dimensions.
    const auto* matrix=op.state.texture[0].matrix;
    float left=float(w),right=0,bottom=float(h),top=0;
    for(const auto& v:op.vertices){
        const auto& t=v.uv[0];
        auto coord=[&](int row){
            return t[0]*matrix[row]+t[1]*matrix[row+4]+t[2]*matrix[row+8]+t[3]*matrix[row+12];
        };
        const float q=coord(3);
        if(!(q>0))return 0;
        const float x=coord(0)*w/q,y=coord(1)*h/q;
        if(!(x>=0&&x<=w&&y>=0&&y<=h))return 0;
        left=std::min(x,left);right=std::max(x,right);bottom=std::min(y,bottom);top=std::max(y,top);
    }
    if(right<=left||top<=bottom)return 0;
    uint64_t result=0;
    for(const auto& p:parts){
        if(right<=p.x||left>=p.x+p.w||top<=p.y||bottom>=p.y+p.h)continue;
        if(!p.key||left<p.x||right>p.x+p.w||bottom<p.y||top>p.y+p.h||result)return 0;
        result=p.key;
    }
    return result;
}
static bool prepare(Op& op,size_t remaining,std::vector<Vertex>& scratch){
    ++window.matched;
    bool projected=false;
    const uint64_t key=material(op,&projected);
    if(!key){if(projected)++window.atlas;else ++window.layout;return false;}
    ++window.materials;++totals.materials;
    hd_model_picker::next.add(key);
    if(!display_settings.hd_models||hd_model_picker::chosen!=key)return false;
    const auto n=op.vertices.size();
    bool refined=false;
    if(n<=frame_budget-spent&&4*n<=remaining){
        spent+=n;
        const double start=now();
        refined=hd_model_geometry::refine(op.vertices.data(),n,scratch);
        const double cost=now()-start;
        window.seconds+=cost;totals.seconds+=cost;
    }
    if(refined){
        ++window.draws;++totals.draws;
        window.vertices+=unsigned(n);totals.vertices+=unsigned(n);
        op.vertices.swap(scratch);
    }else{++window.skipped;++totals.skipped;}
    // A temporary cyan tint marks the selected material while on this row.
    // Never edit the game's arrays, texture pixels or the saved colour state.
    const bool preview=picking();
    if(preview)for(auto& v:op.vertices){
        v.c[0]*=.25f;v.c[1]=std::max(v.c[1],.9f);v.c[2]=1.f;
    }
    return refined||preview;
}
static void finish(const Frame& f){
    hd_model_picker::present(field(f));
    spent=0;
}
static void submit(const std::vector<Vertex>& stream){
    // The client stack restores pointers. Current values used by disabled
    // attributes on the next draw need their own guard.
    glPushAttrib(GL_CURRENT_BIT);
    submit_world_layer(stream.data(),GLsizei(stream.size()),GL_TRIANGLES);
    glPopAttrib();
}
static bool live(GLenum mode,GLsizei count,GLenum type,const void* indices){
    // Native 4:3 does not record a frame. Only read a candidate mesh after
    // confirming the current unit actually samples a known model texture.
    if(!candidate(mode,count)||GetCurrentThreadId()!=thread||wglGetCurrentContext()!=context)return false;
    const GLint prior=tracked_active_texture();
    if(prior!=GL_TEXTURE0)pActiveTexture(GL_TEXTURE0);
    const GLint id=active_binding();
    if(prior!=GL_TEXTURE0)pActiveTexture(prior);
    if(!texture_dump::hd_pieces.count(id)||game_mode()!=1)return false;
    const GLint fbo=world_bindings::draw_target();
    if(!fbo)return false;
    static Op op;
    static std::vector<Vertex> scratch;
    unsigned inputs=127;
    op.mode=mode;op.target=GLuint(fbo);
    op.state=get_state(&op.raster,false,&inputs,false);
    read_draw_vertices(op,inputs,count,type,indices);
    if(!prepare(op,MAX_VERTICES,scratch))return false;
    submit(op.vertices);
    return true;
}
} // namespace hd_field_models
