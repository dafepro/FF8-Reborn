#define GEO_TEST
#include "../src/geometry.cpp"
using namespace geo;

static Op pass(GLuint target,const State& state,GLbitfield clear=0){
    Op op{};op.target=target;op.state=state;op.clear=clear;
    if(clear)return op;
    op.mode=GL_TRIANGLES;
    for(int i:{0,1,3,0,3,2}){
        auto& v=op.vertices.emplace_back();
        v.p[0]=i&1?1.f:-1.f;v.p[1]=i&2?1.f:-1.f;v.p[3]=1;
        v.c[0]=v.c[3]=1;
    }
    return op;
}

static void paint(int w,int lines){
    constexpr int h=540,native=720;
    const int x=(w-native)/2,y=(480-lines)*h/960;
    // Native output is green inside the active region and black in its margins.
    pBindFramebuffer(GL_FRAMEBUFFER,0);glDrawBuffer(GL_BACK);glReadBuffer(GL_BACK);
    glDisable(GL_SCISSOR_TEST);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_SCISSOR_TEST);glScissor(x,y,native,h-2*y);
    glClearColor(0,1,0,1);glClear(GL_COLOR_BUFFER_BIT);
    // A square gives the fallback an aspect check as well as an edge check.
    glScissor(w/2-50,h/2-50,100,100);
    glClearColor(0,0,1,1);glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST);glClearColor(0,0,0,1);
}

static char pixel(int col,int row){
    BYTE rgb[4]{};glReadPixels(col,row,1,1,GL_RGBA,GL_UNSIGNED_BYTE,rgb);
    return rgb[0]>240?'R':rgb[1]>240?'G':rgb[2]>240?'B':'-';
}

static void check_fill(int w){
    constexpr int h=540,native=720;
    for(int col:{2,w-3})for(int row:{2,h/2,h-3})
        demand(pixel(col,row)=='G',"native fallback fills the wide picture");
    const int half=int(std::lround(50.*w/native));
    for(int d:{half-3,half+3}){
        const char expected=d<half?'B':'G';
        demand(pixel(w/2+d,h/2)==expected&&pixel(w/2,h/2+d)==expected,
               "native fallback preserves proportions");
    }
}

static void check(int w,int lines,int scene,bool fallback){
    constexpr int h=540,native=720;
    const int x=(w-native)/2,y=(480-lines)*h/960;
    width=w;height=h;encounter_feedback=0;
    previous={};previous.mode=scene;
    current={};current.mode=encounter_transition;current.started=true;current.w=w;current.h=h;
    paint(w,lines);
    if(w==native){
        demand(!present_encounter(w,h,lines)&&pixel(2,h/2)=='G'&&pixel(2,2)==(y?'-':'G'),
               "4:3 preserves the original wipe and bars");
        return;
    }
    if(fallback){
        demand(present_encounter(w,h,lines),"present unrecognised wipe");
        check_fill(w);
        previous=current;
    }
    // Filter the feedback, then present a red quad with a native 4:3 clip.
    for(GLuint id:{4u,5u}){
        auto& t=current.targets[id];t.active=true;t.texture=id;t.w=640;t.h=480;
    }
    glViewport(0,0,640,480);
    State s=get_state();
    current.ops={pass(4,s,GL_DEPTH_BUFFER_BIT),pass(4,s,GL_COLOR_BUFFER_BIT),
                 pass(5,s,GL_COLOR_BUFFER_BIT),pass(5,s),pass(0,s,GL_COLOR_BUFFER_BIT)};
    s.viewport[0]=x;s.viewport[2]=native;s.viewport[3]=h;
    s.scissor_on=true;std::copy_n(s.viewport,4,s.scissor);
    current.ops.push_back(pass(0,s));current.vertex_count=12;
    auto& seed=current.targets.at(4).seed;
    const bool sweep=fallback&&scene==2;
    if(sweep){
        // Resume an additive sweep instead of clearing at the flash peak.
        // The native pre-draw image is blue. Each replay adds 1/4 red.
        resize(seed,640,480,false);
        pBindFramebuffer(GL_DRAW_FRAMEBUFFER,seed.fbo);
        glClearColor(0,0,1,1);glClear(GL_COLOR_BUFFER_BIT);
        pBindFramebuffer(GL_DRAW_FRAMEBUFFER,0);glClearColor(0,0,0,1);
        auto& add=current.ops[1];add=pass(4,current.ops[0].state);
        add.state.blend=true;add.state.src_rgb=add.state.dst_rgb=GL_ONE;
        for(auto& v:add.vertices)v.c[0]=.25f;
        current.vertex_count+=6;
    }
    auto feedback=[](const Surface& surface,int red){
        pBindFramebuffer(GL_READ_FRAMEBUFFER,surface.fbo);
        BYTE rgb[4]{};glReadPixels(320,240,1,1,GL_RGBA,GL_UNSIGNED_BYTE,rgb);
        pBindFramebuffer(GL_READ_FRAMEBUFFER,0);
        return std::abs(int(rgb[0])-red)<=2&&rgb[1]==0&&rgb[2]==255;
    };
    demand(present_encounter(w,h,lines),"present recognised wipe");
    if(sweep)demand(feedback(replay_targets.at(4),64),"restart uses pre-draw feedback once");
    for(int col:{2,w/2,w-3})
        demand(pixel(col,h/2)=='R',"replay fills both edges even after a fallback frame");
    current.ops.back().state.scissor[2]=native/2;
    demand(present_encounter(w,h,lines)&&pixel(2,h/2)=='R'&&pixel(w/2-2,h/2)=='R'&&
           pixel(w/2+2,h/2)=='-'&&pixel(w-3,h/2)=='-',"partial wipe keeps its clip");
    if(sweep){
        demand(feedback(replay_targets.at(4),128)&&feedback(seed,0),"sweep accumulates only in private feedback");
        release(seed);
    }
    demand(glGetError()==GL_NO_ERROR,"encounter OpenGL state");
}

static void check_entry(){
    constexpr int h=540,native=720;
    Frame f;f.w=960;f.h=h;f.mode=3;
    auto arm=[&]{
        Frame wipe;wipe.mode=encounter_transition;wipe.w=960;wipe.h=h;
        demand(!battle_entry.track(wipe,true)&&battle_entry.active,"a wipe arms the next swaps");
    };
    battle_entry={};
    demand(!battle_entry.track(f,true),"ordinary battles without a wipe keep their own fit");
    arm();
    // The callback can change before the engine has a battle canvas. Empty
    // and failed captures still have an actual picture in the back buffer.
    auto bridge=[&]{
        width=f.w;height=f.h;
        demand(battle_entry.track(f,true),"battle handoff remains active");
        paint(f.w,432);
        demand(present_battle_entry(f),"widen the current battle loading picture");
        check_fill(f.w);
        demand(encounter_native.w==f.w&&encounter_native.h==f.h,"backup matches this swap");
        blit(encounter_native.fbo,0,f.w,f.h,f.w,f.h,GL_COLOR_BUFFER_BIT);
        demand(pixel(2,h/2)=='-'&&pixel(f.w-3,h/2)=='-'&&pixel(f.w/2+55,h/2)=='G',
               "post-swap restore keeps native pixels available to the game");
    };
    f.mode=0;bridge();
    f.mode=-1;bridge();
    f.mode=3;f.valid=false;f.w=1280;bridge();
    f.valid=true;f.w=864;f.started=true;
    State s{};s.viewport[0]=(f.w-native)/2;s.viewport[2]=native;s.viewport[3]=h;
    f.ops={pass(0,s)};
    demand(!WideView(f,true).outer_width,"a bare final copy has no battle projection");
    bridge();
    battle_entry.finish(false);
    demand(battle_entry.active,"a failed replay cannot end the handoff");
    // A full-width output must never be zoomed a second time.
    f.ops.back().state.viewport[0]=0;f.ops.back().state.viewport[2]=f.w;
    demand(!present_battle_entry(f)&&pixel(2,h/2)=='-'&&pixel(f.w/2+55,h/2)=='G',
           "already-wide output remains untouched");
    f.ops.back().state=s;
    auto& scene=f.targets[7];scene.active=true;scene.w=640;scene.h=480;
    State canvas{};canvas.projection[0]=2.f/640;
    canvas.viewport[2]=640;canvas.viewport[3]=480;canvas.scissor_on=true;
    canvas.scissor[1]=24;canvas.scissor[2]=640;canvas.scissor[3]=432;
    f.ops.insert(f.ops.begin(),pass(7,canvas));
    demand(WideView(f,true).outer_width==f.w,"regular wide battle is ready");
    battle_entry.finish(true);
    demand(!battle_entry.active&&!battle_entry.track(f,true),"normal combat takes over");
    for(int mode:{1,2,after_battle_mode,6,8}){
        arm();f.mode=mode;
        demand(!battle_entry.track(f,true)&&!battle_entry.active,"unrelated modes cancel the handoff");
    }
    arm();f.mode=3;
    demand(!battle_entry.track(f,false)&&!battle_entry.active,"wide option disabled");
    arm();f.w=native;
    demand(!battle_entry.track(f,true)&&!battle_entry.active&&!present_battle_entry(f),"resize to native aspect");
    arm();f.w=960;f.ops.clear();f.started=false;
    for(int i=0;i<60;++i)
        demand(battle_entry.track(f,true),"keep the transient fit while loading");
    demand(!battle_entry.track(f,true)&&!battle_entry.active,"stop after sixty unknown swaps");
    arm();f.layout_override=6;
    demand(!battle_entry.track(f,true)&&!battle_entry.active,"early menu uses its own fit");
    arm();f.layout_override=-1;f.travel=Frame::Travel::scene;
    demand(!battle_entry.track(f,true)&&!battle_entry.active,"outgoing travel keeps its own fit");
    demand(glGetError()==GL_NO_ERROR,"battle handoff OpenGL state");
    arm();idle_valid=idle_frame=true;
    forget_deleted_context();
    demand(!battle_entry.active&&!idle_valid&&!idle_frame,"context exit clears entry and idle state");
}

int main(){
    HWND window=CreateWindowA("STATIC","Battle wipe",WS_POPUP,0,0,1280,540,
                              nullptr,nullptr,GetModuleHandleA(nullptr),nullptr);
    HDC dc=GetDC(window);
    PIXELFORMATDESCRIPTOR fmt{sizeof(fmt),1,PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER,PFD_TYPE_RGBA,32};
    demand(SetPixelFormat(dc,ChoosePixelFormat(dc,&fmt),&fmt)&&
           wglMakeCurrent(dc,wglCreateContext(dc))&&initialize_gl(),"OpenGL context");
    display_settings.wide=window_wide=true;
    for(int lines:{448,480})for(int w:{720,864,960,1280}){
        check(w,lines,1,false);
        check(w,lines,1,true);
        check(w,lines,2,false);
        check(w,lines,2,true);
    }
    check_entry();
    puts("Field and world battle wipes and handoff verified at 4:3, 16:10, 16:9 and ultrawide");
}
