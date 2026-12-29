#define GEO_TEST
#undef NDEBUG
#include "../src/geometry.cpp"
#include <cassert>
using namespace geo;
namespace td=texture_dump;

static void pack(){
    // Synthetic, uniformly red tiles. Only native alpha varies.
    char temp[MAX_PATH]{},path[MAX_PATH]{};
    assert(GetTempPathA(MAX_PATH,temp)&&GetTempFileNameA(temp,"qtp",0,path));
    td::hd_file=CreateFileA(path,GENERIC_READ|GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,
                            FILE_FLAG_DELETE_ON_CLOSE|FILE_ATTRIBUTE_TEMPORARY,nullptr);
    assert(td::hd_file!=INVALID_HANDLE_VALUE);
    std::vector<BYTE> blocks(td::HTILE*td::HP*td::HP);
    for(size_t i=0;i<blocks.size();i+=10)blocks[i]=255;
    DWORD bytes=0;
    assert(WriteFile(td::hd_file,blocks.data(),DWORD(blocks.size()),&bytes,nullptr)&&bytes==blocks.size());
}

static void alpha(GLuint id,BYTE expected){
    glBindTexture(GL_TEXTURE_2D,id);
    for(int level:{0,1}){
        if(level&&!td::mipmap_proc())continue;
        GLint size=0;glGetTexLevelParameteriv(GL_TEXTURE_2D,level,GL_TEXTURE_WIDTH,&size);
        assert(size==(td::HD>>level));
        std::vector<BYTE> pixels(size_t(size)*size*4);
        glGetTexImage(GL_TEXTURE_2D,level,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
        for(size_t i=3;i<pixels.size();i+=4)assert(pixels[i]==expected);
    }
    assert(glGetError()==GL_NO_ERROR);
}

int main(){
    HWND window=CreateWindowA("STATIC","Battle page snapshots",WS_POPUP,0,0,64,64,nullptr,nullptr,GetModuleHandleA(nullptr),nullptr);
    HDC hdc=GetDC(window);
    PIXELFORMATDESCRIPTOR fmt{sizeof(fmt),1,PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER,PFD_TYPE_RGBA,32};
    assert(SetPixelFormat(hdc,ChoosePixelFormat(hdc,&fmt),&fmt)&&wglMakeCurrent(hdc,wglCreateContext(hdc))&&initialize_gl());
    pack();

    GLuint source=0;glGenTextures(1,&source);
    td::HdKnown info{};info.pasted=td::HP*td::HP;
    for(unsigned i=0;i<td::HP*td::HP;++i)info.tiles[i]=i;
    auto page=[&](uint64_t layout,BYTE coverage,GLint filter=GL_LINEAR){
        std::vector<BYTE> pixels(256*256*4,coverage);
        glBindTexture(GL_TEXTURE_2D,source);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,filter);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,filter);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,256,256,0,GL_BGRA,GL_UNSIGNED_BYTE,pixels.data());
        info.layout=layout;info.content=td::hd_content(pixels.data(),1024);
        td::hd_last[source]={std::make_shared<std::vector<BYTE>>(pixels),info.content};
        const GLuint id=td::hd_direct_page(source,&info);
        assert(id&&id!=source&&glGetError()==GL_NO_ERROR);
        return id;
    };

    page_retirement.presented_mode=2;const GLuint world=page(1,255);
    assert(!texture_cache.count(world)&&!td::hd_direct.at(1).frozen);
    page_retirement.presented_mode=3;
    info.tiles[0]=0xffffffffu;--info.pasted;
    const GLuint mixed=page(2,255);
    assert(!texture_cache.count(mixed)&&!td::hd_direct.at(2).frozen);
    info.tiles[0]=0;++info.pasted;
    const GLuint shared=page(3,255);
    const unsigned copies=texture_copies;
    auto frame=freeze_texture(shared);
    assert(frame==td::hd_direct.at(3).frozen&&frame->id==shared&&texture_copies==copies);
    alpha(shared,255);
    assert(page(3,255,GL_NEAREST)==shared);
    assert(texture_parameters().mag_filter==GL_NEAREST);
    {
        // A replay can override the direct sampler; Guard must restore it.
        Frame saved{};saved.ops.emplace_back();
        auto& state=saved.ops.back().state.texture[0];state.id=GLint(shared);state.copy=frame;
        glBindTexture(GL_TEXTURE_2D,source);
        {
            Guard guard(saved);
            glBindTexture(GL_TEXTURE_2D,shared);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        }
        glBindTexture(GL_TEXTURE_2D,shared);
        assert(texture_parameters().mag_filter==GL_NEAREST&&glGetError()==GL_NO_ERROR);
    }
    const GLuint rewritten=page(3,64);
    assert(rewritten!=shared&&!texture_cache.count(shared)&&!td::hd_direct.at(3).frozen);
    alpha(frame->id,255);alpha(rewritten,64);
    frame.reset();assert(!glIsTexture(shared));
    const unsigned updated=td::hd_direct_updates;
    assert(page(3,127)==rewritten&&td::hd_direct_updates==updated+1);alpha(rewritten,127);

    const GLuint evicted=page(4,200);
    auto old=freeze_texture(evicted);
    for(unsigned i=0;i<td::HD_DIRECT;++i)page(10+i,BYTE(i+1));
    assert(!td::hd_direct.count(4)&&!texture_cache.count(evicted));
    alpha(old->id,200);old.reset();assert(!glIsTexture(evicted));
    const GLuint toggled=page(20,255);
    auto held=freeze_texture(toggled);
    hd_refresh=true;td::hd_sync();
    assert(td::hd_direct.empty()&&!texture_cache.count(toggled));alpha(held->id,255);
    held.reset();assert(!glIsTexture(toggled));

    // The new context may have reused an old name before a late frame release.
    pack();const GLuint doomed=page(30,99);auto outstanding=freeze_texture(doomed);
    assert(outstanding->id==doomed);
    CloseHandle(td::hd_file);td::hd_file=INVALID_HANDLE_VALUE;
    HGLRC first=wglGetCurrentContext();
    assert(wglMakeCurrent(nullptr,nullptr)&&delete_context_hook(first));
    assert(!loaded&&td::hd_direct.empty()&&texture_cache.empty()&&page_retirement.presented_mode==-1);
    assert(wglMakeCurrent(hdc,wglCreateContext(hdc))&&initialize_gl());
    glBindTexture(GL_TEXTURE_2D,doomed);assert(glIsTexture(doomed));
    outstanding.reset();assert(glIsTexture(doomed)&&glGetError()==GL_NO_ERROR);
    glDeleteTextures(1,&doomed);
    HGLRC last=wglGetCurrentContext();
    assert(wglMakeCurrent(nullptr,nullptr)&&delete_context_hook(last));
    puts("Battle page sharing, sampler restore, alpha and mip preservation, eviction, refresh and context replacement passed.");
}
