#pragma once
// Fields and the world map create temporary page textures and filter targets.
// Deleting each one while the GPU is still drawing its page serializes the
// driver. Retire their GL names together after presentation, so the next
// limiter wait can absorb the cost.
// Only the game's observed 2D page allocations can enter the batch.
struct PageRetirement {
    struct Slot {GLuint id=0;bool page=false,field=false;};
    // A collision only drops an optimization. The full GL name must match.
    std::array<Slot,512> slots{};
    std::array<GLuint,128> retired{};
    unsigned count=0;
    struct Stats {
        unsigned batches=0,batched=0,immediate=0;
        double cleanup=0;
        void report(FILE* stream,const char* mode){
            if(stream&&(batches||immediate))
                fprintf(stream,"%s pages retired %u in %u batches, %u immediate | %.3f ms per batch\n",
                        mode,batched,batches,immediate,batches?1000*cleanup/batches:0.);
            *this={};
        }
    } world_stats,field_stats;
    // The engine may tear down its guest pages before it deletes GL
    // objects on Exit. Use only the mode sampled at the frame boundary.
    int presented_mode=-1;
    bool in_world=false,field_batch=false;
    bool in_field()const;
    Slot& slot(GLuint id){return slots[id%slots.size()];}
    void forget(GLuint id){if(id&&slot(id).id==id)slot(id)={};}
    void generated(GLuint id,bool field=false){if((in_world||field)&&id)slot(id)={id,false,field};}
    void image(GLuint id,GLsizei w,GLsizei h,const void* pixels){
        if(!id||slot(id).id!=id)return;
        if(!(slot(id).field ? in_field() : in_world)){forget(id);return;}
        slot(id).page=w==h&&(pixels?w==256:w==512);
    }
    bool pending(GLuint id)const{
        return count&&id&&std::find(retired.begin(),retired.begin()+count,id)!=retired.begin()+count;
    }
    void flush(){
        if(!count||GetCurrentThreadId()!=thread||!context||wglGetCurrentContext()!=context)return;
        // None of these names was attached to a bound framebuffer at
        // deletion. Don't detach one from a different FBO bound since then.
        const GLint draw=bound_framebuffer(GL_DRAW_FRAMEBUFFER_BINDING);
        const GLint read=bound_framebuffer(GL_READ_FRAMEBUFFER_BINDING);
        if(draw||read)pBindFramebuffer(GL_FRAMEBUFFER,0);
        const double start=now();
        real_delete_textures(GLsizei(count),retired.data());
        auto& stats=field_batch?field_stats:world_stats;
        stats.cleanup+=now()-start;++stats.batches;stats.batched+=count;
        count=0;field_batch=false;
        if(draw)pBindFramebuffer(GL_DRAW_FRAMEBUFFER,draw);
        if(read)pBindFramebuffer(GL_READ_FRAMEBUFFER,read);
    }
    void report(FILE* stream){
        world_stats.report(stream,"world");
        field_stats.report(stream,"field");
    }
    void use(GLuint id){
        // A legacy bind can recreate a deleted name without glGenTextures.
        if(pending(id))flush();
    }
    void binding(GLenum target,GLuint id){
        if(!id)return;
        use(id);
        if(slot(id).id==id&&(target!=GL_TEXTURE_2D||known_unit()<0))forget(id);
    }
    void attachment(GLenum point,GLuint id){
        use(id);
        if(point!=GL_COLOR_ATTACHMENT0)forget(id);
    }
    bool defer(GLsizei n,const GLuint* ids,bool field=false);
    struct Update {
        bool owner;
        Update();
        ~Update();
    };
};
static PageRetirement page_retirement;
