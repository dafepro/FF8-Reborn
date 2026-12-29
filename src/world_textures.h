#pragma once
// The world creates page textures and short-lived filter targets in pairs.
// Deleting each one while the GPU is still drawing its page serializes the
// driver. Retire their GL names together after the limiter wait, once the
// GPU has had time to finish.
// Only the game's observed 2D page allocations can enter the batch.
struct WorldTextures {
    struct Slot {GLuint id=0;bool page=false;};
    // A collision only drops an optimization. The full GL name must match.
    std::array<Slot,512> slots{};
    std::array<GLuint,128> retired{};
    unsigned count=0;
    unsigned batches=0,batched=0,immediate=0;
    double cleanup=0;
    bool active=false;
    Slot& slot(GLuint id){return slots[id%slots.size()];}
    void forget(GLuint id){if(id&&slot(id).id==id)slot(id)={};}
    void generated(GLuint id){if(active&&id)slot(id)={id,false};}
    void image(GLuint id,GLsizei w,GLsizei h,const void* pixels){
        if(!active||!id||slot(id).id!=id)return;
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
        cleanup+=now()-start;++batches;batched+=count;
        count=0;
        if(draw)pBindFramebuffer(GL_DRAW_FRAMEBUFFER,draw);
        if(read)pBindFramebuffer(GL_READ_FRAMEBUFFER,read);
    }
    void report(FILE* stream){
        if(stream&&(batches||immediate))
            fprintf(stream,"world pages retired %u in %u batches, %u immediate | %.3f ms per batch\n",
                    batched,batches,immediate,batches?1000*cleanup/batches:0.);
        batches=batched=immediate=0;cleanup=0;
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
    bool defer(GLsizei n,const GLuint* ids);
    struct Update {
        bool owner;
        Update();
        ~Update();
    };
};
static WorldTextures world_textures;
