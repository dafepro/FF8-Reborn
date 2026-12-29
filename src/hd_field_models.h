#pragma once
// Runs only on the renderer thread. Match a known character material at draw time,
// before the engine can recycle this texture name for the next character.
namespace hd_field_models {
struct DrawCounts {
    unsigned recognized=0,refined=0,skipped=0,capped=0;
};
static DrawCounts totals;
// Detailed costs are logged per interval. Only draw counts go into reports.
struct Interval : DrawCounts {
    unsigned candidates=0,layout_rejected=0,atlas_rejected=0;
    unsigned attempted_vertices=0,refined_vertices=0;
    double seconds=0;
};
static Interval interval;
// One shared budget in the game's draw order. Count even an unsuccessful
// refinement. Never abort half a batch or go over the output vertex cap.
static constexpr size_t frame_budget=hd_model_geometry::max_vertices;
static constexpr double time_limit=.002;
struct Budget {
    size_t spent=0;
    double elapsed=0;
    bool allows(size_t count)const{return count<=frame_budget-spent&&elapsed<time_limit;}
};
static Budget budget;
static bool field(const Frame& f){
    return f.mode==1&&f.layout()==1&&!f.menu_edge&&!f.field_movie&&f.opening==Frame::Opening::none;
}
static bool candidate(GLenum mode,GLsizei count){
    return mode==GL_TRIANGLES&&count>=12&&count%3==0&&size_t(count)<=hd_model_geometry::max_vertices&&
           display_settings.hd_models&&enabled&&loaded&&!inside&&field(current)&&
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
    const auto n=op.vertices.size();
    if(!display_settings.hd_models)return false;
    if(!budget.allows(n)||4*n>remaining){
        ++interval.capped;++totals.capped;return false;
    }
    ++interval.candidates;
    bool projected=false;
    if(!material(op,&projected)){
        if(projected)++interval.atlas_rejected;else ++interval.layout_rejected;
        return false;
    }
    ++interval.recognized;++totals.recognized;
    budget.spent+=n;interval.attempted_vertices+=unsigned(n);
    const double start=now();
    const bool refined=hd_model_geometry::refine(op.vertices.data(),n,scratch);
    const double cost=now()-start;
    budget.elapsed+=cost;interval.seconds+=cost;
    if(!refined){++interval.skipped;++totals.skipped;return false;}
    ++interval.refined;++totals.refined;
    interval.refined_vertices+=unsigned(n);
    op.vertices.swap(scratch);
    return true;
}
static void reset_budget(){budget={};}
static void submit(const std::vector<Vertex>& stream){
    // The client stack restores pointers. Current values used by disabled
    // attributes on the next draw need their own guard.
    glPushAttrib(GL_CURRENT_BIT);
    submit_vertex_stream(stream.data(),GLsizei(stream.size()),GL_TRIANGLES);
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
    if(!texture_dump::hd_pieces.count(id))return false;
    if(!budget.allows(size_t(count))){++interval.capped;++totals.capped;return false;}
    if(game_mode()!=1)return false;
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
