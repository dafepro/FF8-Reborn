#define GEO_TEST
#undef NDEBUG
#include "../src/geometry.cpp"
#include <cassert>

using namespace geo;

// A curved patch with a known continuous UV gradient. Projection is in the
// renderer's native 640 x 480 grid with reciprocal depth in the fourth slot.
static Vertex sample_point(int x,int y){
    const float a=x*.19f,b=y*.19f;
    const float z=500.f-120.f*std::cos(a)*std::cos(b);
    Vertex v{};
    v.p[0]=320.f+320.f*120.f*std::sin(a)*std::cos(b)/z;
    v.p[1]=240.f+320.f*120.f*std::sin(b)/z;
    v.p[2]=z/1000.f;v.p[3]=1.f/z;
    v.uv[0][0]=.5f+x*.1f;v.uv[0][1]=.5f+y*.1f;v.uv[0][3]=1;
    std::fill_n(v.c,4,1.f);
    return v;
}

static GLuint make_program(){
    using retro_display::procedure;
    const auto new_program=procedure<PFNGLCREATEPROGRAMPROC>("glCreateProgram");
    const auto new_shader=procedure<PFNGLCREATESHADERPROC>("glCreateShader");
    const auto source=procedure<PFNGLSHADERSOURCEPROC>("glShaderSource");
    const auto compile=procedure<PFNGLCOMPILESHADERPROC>("glCompileShader");
    const auto attach=procedure<PFNGLATTACHSHADERPROC>("glAttachShader");
    const auto dispose=procedure<PFNGLDELETESHADERPROC>("glDeleteShader");
    const auto link=procedure<PFNGLLINKPROGRAMPROC>("glLinkProgram");
    assert(new_program&&new_shader&&source&&compile&&attach&&dispose&&link);
    const GLuint result=new_program();
    auto shader=[&](GLenum type,const char* text){
        const GLuint name=new_shader(type);
        source(name,1,&text,nullptr);compile(name);attach(result,name);dispose(name);
    };
    shader(GL_VERTEX_SHADER,"#version 120\nvarying vec2 uv; void main(){"
        "gl_Position=vec4((gl_Vertex.xy-vec2(320.,240.))/96.,0.,1.)/gl_Vertex.w;"
        "uv=gl_MultiTexCoord0.xy;}");
    shader(GL_FRAGMENT_SHADER,"#version 120\nvarying vec2 uv; uniform sampler2D page;"
        "void main(){gl_FragColor=texture2D(page,uv);}");
    link(result);GLint ok=0;pGetProgramiv(result,GL_LINK_STATUS,&ok);assert(ok);
    return result;
}

static void check_live(GLuint texture,const std::vector<Vertex>& base,const std::vector<BYTE>& expected){
    // Native 4:3 uses the live path without record_draw. Supply a miniature
    // guest page table containing just the EFIGS field mode word.
    EngineLayout layout=engine_layouts[0];layout.guest_pages=0;layout.mode=0;
    uint16_t mode=1;
    uint32_t page=uint32_t(uintptr_t(&mode));
    engine_layout=&layout;engine=reinterpret_cast<HMODULE>(&page);
    current.mode=1;display_settings.wide=false;loaded=true;
    thread=GetCurrentThreadId();context=wglGetCurrentContext();
    constexpr uint64_t key=0x1234432112344321ULL;
    texture_dump::hd_pieces[texture]={{0,0,64,64,GL_RGBA,{},key,64,64}};
    glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,640,0,480,-1,1);
    pBindBuffer(GL_ARRAY_BUFFER,0);pBindBuffer(GL_ELEMENT_ARRAY_BUFFER,0);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);pClientActiveTexture(GL_TEXTURE0);
    glVertexPointer(4,GL_FLOAT,sizeof(Vertex),base.data()->p);
    glTexCoordPointer(4,GL_FLOAT,sizeof(Vertex),base.data()->uv[0]);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    std::vector<GLushort> indices(base.size());
    for(size_t i=0;i<indices.size();++i)indices[i]=GLushort(i);
    auto live=[&]{
        return hd_field_models::live(GL_TRIANGLES,GLsizei(indices.size()),GL_UNSIGNED_SHORT,indices.data());
    };
    glClear(GL_COLOR_BUFFER_BIT);
    display_settings.hd_models=false;assert(!live());
    display_settings.hd_models=true;mode=2;assert(!live());mode=1;
    GLuint second=0;glGenTextures(1,&second);glBindTexture(GL_TEXTURE_2D,second);
    const BYTE solid[]={41,173,222,255};
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,solid);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    assert(!live()); // The first material is known, this texture is not.
    BYTE center[4];glReadPixels(96,96,1,1,GL_RGBA,GL_UNSIGNED_BYTE,center);
    assert(!center[2]&&hd_field_models::totals.refined==0);
    glBindTexture(GL_TEXTURE_2D,texture);
    assert(live()&&hd_field_models::totals.refined==1);
    std::vector<BYTE> pixels(expected.size());
    glReadPixels(0,0,192,192,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    assert(pixels==expected&&glGetError()==GL_NO_ERROR);
    // Another actor in the same frame uses a different material.
    texture_dump::hd_pieces[second]={{0,0,1,1,GL_RGBA,{},key+1,1,1}};
    glBindTexture(GL_TEXTURE_2D,second);
    assert(live()&&hd_field_models::totals.refined==2);
    glReadPixels(96,96,1,1,GL_RGBA,GL_UNSIGNED_BYTE,center);
    assert(!memcmp(center,solid,sizeof(solid))&&glGetError()==GL_NO_ERROR);
    hd_field_models::reset_budget();
    glBindTexture(GL_TEXTURE_2D,texture);glDeleteTextures(1,&second);
    texture_dump::hd_pieces.clear();engine=nullptr;engine_layout=&engine_layouts[0];
}

static void check_draw(){
    std::vector<Vertex> base,refined;
    for(int y=-4;y<4;++y)for(int x=-4;x<4;++x){
        auto a=sample_point(x,y),b=sample_point(x+1,y),c=sample_point(x,y+1),d=sample_point(x+1,y+1);
        base.insert(base.end(),{a,b,c,c,b,d});
    }
    assert(hd_model_geometry::refine(base.data(),base.size(),refined)&&refined.size()==4*base.size());
    const GLuint program=make_program();pUseProgram(program);
    GLuint texture=0;glGenTextures(1,&texture);glBindTexture(GL_TEXTURE_2D,texture);
    BYTE gradient[64][64][4]{};
    for(int y=0;y<64;++y)for(int x=0;x<64;++x){
        auto* p=gradient[y][x];p[0]=x*4;p[1]=y*4;p[2]=203;p[3]=255;
    }
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,64,64,0,GL_RGBA,GL_UNSIGNED_BYTE,gradient);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glEnable(GL_CULL_FACE);glCullFace(GL_BACK);glDisable(GL_DITHER);

    // Sentinel client state uses offsets into a VBO. The submitted CPU
    // pointers and all four texture arrays must be local to the draw.
    GLuint buffers[2];pGenBuffers(2,buffers);
    pBindBuffer(GL_ARRAY_BUFFER,buffers[0]);pBufferData(GL_ARRAY_BUFFER,256,nullptr,GL_STATIC_DRAW);
    pBindBuffer(GL_ELEMENT_ARRAY_BUFFER,buffers[1]);
    const auto position=reinterpret_cast<void*>(16),uv=reinterpret_cast<void*>(32);
    glVertexPointer(3,GL_FLOAT,48,position);glEnableClientState(GL_VERTEX_ARRAY);
    pClientActiveTexture(GL_TEXTURE2);glTexCoordPointer(2,GL_FLOAT,48,uv);glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    assert(glGetError()==GL_NO_ERROR);
    auto draw=[&](const std::vector<Vertex>& vertices){
        glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT);
        glColor4f(.125f,.5f,.75f,1);glNormal3f(1,0,0);glTexCoord2f(.375f,.625f);
        hd_field_models::submit(vertices);
        float colour[4],normal[3],coords[4];
        glGetFloatv(GL_CURRENT_COLOR,colour);glGetFloatv(GL_CURRENT_NORMAL,normal);
        glGetFloatv(GL_CURRENT_TEXTURE_COORDS,coords);
        assert(colour[0]==.125f&&colour[1]==.5f&&normal[0]==1&&normal[2]==0);
        assert(coords[0]==.375f&&coords[1]==.625f);
        auto read=[](GLenum name){GLint n=-1;glGetIntegerv(name,&n);return GLuint(n);};
        assert(read(GL_CURRENT_PROGRAM)==program&&read(GL_TEXTURE_BINDING_2D)==texture);
        assert(read(GL_ARRAY_BUFFER_BINDING)==buffers[0]&&read(GL_ELEMENT_ARRAY_BUFFER_BINDING)==buffers[1]);
        assert(read(GL_CLIENT_ACTIVE_TEXTURE)==GL_TEXTURE2&&glIsEnabled(GL_TEXTURE_COORD_ARRAY));
        assert(read(GL_VERTEX_ARRAY_BUFFER_BINDING)==buffers[0]&&read(GL_TEXTURE_COORD_ARRAY_BUFFER_BINDING)==buffers[0]);
        void* pointer=nullptr;glGetPointerv(GL_VERTEX_ARRAY_POINTER,&pointer);assert(pointer==position);
        glGetPointerv(GL_TEXTURE_COORD_ARRAY_POINTER,&pointer);assert(pointer==uv);
        assert(read(GL_VERTEX_ARRAY_SIZE)==3&&read(GL_VERTEX_ARRAY_STRIDE)==48&&read(GL_TEXTURE_COORD_ARRAY_SIZE)==2);
        assert(!glIsEnabled(GL_COLOR_ARRAY)&&!glIsEnabled(GL_NORMAL_ARRAY)&&glIsEnabled(GL_VERTEX_ARRAY));
        pClientActiveTexture(GL_TEXTURE0);assert(!glIsEnabled(GL_TEXTURE_COORD_ARRAY));pClientActiveTexture(GL_TEXTURE2);
        std::vector<BYTE> pixels(192*192*4);
        glReadPixels(0,0,192,192,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
        assert(glGetError()==GL_NO_ERROR);
        return pixels;
    };
    const auto a=draw(base),b=draw(refined);
    assert(draw(base)==a);
    // The patch covers the inner square. Check every pixel for cracks and
    // UV drift as well as direction of both gradient axes.
    for(int y=-40;y<40;++y)for(int x=-40;x<40;++x){
        const size_t i=4*((96+y)*192+96+x);
        assert(a[i+2]==203&&b[i+2]==203);
        for(int k=0;k<2;++k){
            assert(std::abs(int(a[i+k])-int(b[i+k]))<=3);
            if((k?y:x)<-24)assert(b[i+k]<100);
            if((k?y:x)>24)assert(b[i+k]>155);
        }
    }
    assert(!b[2]&&!b[b.size()-2]);
    check_live(texture,base,b);
    pUseProgram(0);retro_display::procedure<PFNGLDELETEPROGRAMPROC>("glDeleteProgram")(program);
    glDeleteTextures(1,&texture);retro_display::procedure<PFNGLDELETEBUFFERSPROC>("glDeleteBuffers")(2,buffers);
}

int main(){
    HWND window=CreateWindowA("STATIC","Mesh draw",WS_POPUP,0,0,192,192,nullptr,nullptr,GetModuleHandleA(nullptr),nullptr);
    HDC drawable=GetDC(window);
    PIXELFORMATDESCRIPTOR format{sizeof(format),1,PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER,PFD_TYPE_RGBA,32};
    assert(SetPixelFormat(drawable,ChoosePixelFormat(drawable,&format),&format)&&
           wglMakeCurrent(drawable,wglCreateContext(drawable))&&initialize_gl());
    Surface target;resize(target,192,192,false);pBindFramebuffer(GL_FRAMEBUFFER,target.fbo);
    glReadBuffer(GL_COLOR_ATTACHMENT0);glDrawBuffer(GL_COLOR_ATTACHMENT0);glViewport(0,0,192,192);
    check_draw();
    release(target);assert(glGetError()==GL_NO_ERROR);
    const auto context=wglGetCurrentContext();
    wglMakeCurrent(nullptr,nullptr);wglDeleteContext(context);ReleaseDC(window,drawable);DestroyWindow(window);
    puts("Projected field mesh UV pixels, coverage, remapping and client state restoration passed.");
}
