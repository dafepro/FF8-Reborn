// Verify real texture transfers while the game has non-default pixel stores
// and buffers bound. The pack is synthetic, with no FFVIII data.
#define GEO_TEST
#undef NDEBUG
#include "../src/geometry.cpp"
#include <cassert>
using namespace geo;
namespace td=texture_dump;

static GLuint buffers[2]{};
static GLint get(GLenum key){GLint value=0;glGetIntegerv(key,&value);return value;}
static void check_state(){
    assert(get(GL_PIXEL_UNPACK_BUFFER_BINDING)==GLint(buffers[0]));
    assert(get(GL_UNPACK_ROW_LENGTH)==1040&&get(GL_UNPACK_ALIGNMENT)==8);
    assert(get(GL_UNPACK_SKIP_ROWS)==2&&get(GL_UNPACK_SKIP_PIXELS)==3);
    assert(get(GL_PIXEL_PACK_BUFFER_BINDING)==GLint(buffers[1]));
    assert(get(GL_PACK_ROW_LENGTH)==1044&&get(GL_PACK_ALIGNMENT)==2);
    assert(get(GL_PACK_SKIP_ROWS)==4&&get(GL_PACK_SKIP_PIXELS)==1);
    assert(glGetError()==GL_NO_ERROR);
}
static void check_image(GLuint texture,int side,const std::vector<BYTE>& expected){
    check_state();
    assert(texture&&get(GL_TEXTURE_BINDING_2D)==GLint(texture));
    GLint w=0,h=0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&w);
    glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&h);
    assert(w==side&&h==side);
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    pBindBuffer(GL_PIXEL_PACK_BUFFER,0);
    glPixelStorei(GL_PACK_ROW_LENGTH,0);glPixelStorei(GL_PACK_ALIGNMENT,4);
    glPixelStorei(GL_PACK_SKIP_ROWS,0);glPixelStorei(GL_PACK_SKIP_PIXELS,0);
    std::vector<BYTE> pixels(expected.size());
    glGetTexImage(GL_TEXTURE_2D,0,GL_BGRA,GL_UNSIGNED_BYTE,pixels.data());
    glPopClientAttrib();
    check_state();assert(pixels==expected);
}
// Simulate a driver refusing a map. The same page must still be sent
// from host memory and no pixel store or PBO binding can leak.
static void* APIENTRY refuse_map(GLenum,GLintptr,GLsizeiptr,GLbitfield){return nullptr;}
static void pages(){
    std::vector<BYTE> pixels(size_t(td::HD)*td::HD*4);
    for(size_t n=0;n<pixels.size();++n)pixels[n]=BYTE(n*7+(n>>12));
    const GLuint first=td::hd_keep(1,pixels.data());
    check_image(first,td::HD,pixels);
    // Exercise the subimage update when recycling the oldest entry.
    for(unsigned i=1;i<td::HD_CACHE;++i)td::hd_cache[i+1]={0,++td::hd_clock};
    for(auto& value:pixels)value^=0x5a;
    const GLuint reused=td::hd_keep(1000,pixels.data());
    assert(reused==first);
    check_image(reused,td::HD,pixels);
    if(td::hd_transfer.buffer&&!td::hd_transfer.disabled){
        td::hd_transfer.map=refuse_map;
        td::hd_cache.clear();
        for(auto& value:pixels)value^=0x2e;
        const GLuint check=td::hd_keep(1001,pixels.data());
        assert(td::hd_transfer.disabled);
        check_image(check,td::HD,pixels);
    }
}
static void tiles(){
    std::vector<BYTE> pack(2*td::HTILE);
    for(size_t n=0;n<pack.size();++n)pack[n]=BYTE((n>>3)+53*n);
    td::hd_file=CreateFileA("hd-unpack.tmp",GENERIC_READ|GENERIC_WRITE,0,nullptr,CREATE_NEW,
                            FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
    DWORD written=0;assert(td::hd_file!=INVALID_HANDLE_VALUE);
    assert(WriteFile(td::hd_file,pack.data(),DWORD(pack.size()),&written,nullptr)&&written==pack.size());
    constexpr int side=td::HT*td::HS;
    std::vector<BYTE> pixels(side*side*4);
    td::hd_decode_tile<false>(pack.data(),pixels.data(),side,255);
    const GLuint first=td::hd_tile(0);
    check_image(first,side,pixels);
    assert(td::hd_tile(0)==first);check_state();
    for(unsigned i=1;i<td::HD_TILES;++i)td::hd_tiles[i+1]={0,++td::hd_clock};
    td::hd_decode_tile<false>(pack.data()+td::HTILE,pixels.data(),side,255);
    const GLuint reused=td::hd_tile(1);
    assert(reused==first);check_image(reused,side,pixels);
    CloseHandle(td::hd_file);td::hd_file=INVALID_HANDLE_VALUE;
}
int main(){
    HWND window=CreateWindowA("STATIC","HD uploads",WS_POPUP,0,0,64,64,nullptr,nullptr,GetModuleHandleA(nullptr),nullptr);
    HDC drawable=GetDC(window);
    PIXELFORMATDESCRIPTOR fmt{sizeof(fmt),1,PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER,PFD_TYPE_RGBA,32};
    assert(SetPixelFormat(drawable,ChoosePixelFormat(drawable,&fmt),&fmt));
    HGLRC rc=wglCreateContext(drawable);assert(rc&&wglMakeCurrent(drawable,rc)&&initialize_gl());
    Surface offscreen;resize(offscreen,2,2,false,true);
    pBindFramebuffer(GL_DRAW_FRAMEBUFFER,offscreen.fbo);glDrawBuffer(GL_COLOR_ATTACHMENT0);
    glEnable(GL_TEXTURE_2D);
    GLuint source=0;glGenTextures(1,&source);glBindTexture(GL_TEXTURE_2D,source);
    std::vector<BYTE> original(256*256*4,33);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,256,256,0,GL_BGRA,GL_UNSIGNED_BYTE,original.data());
    glPixelStorei(GL_UNPACK_ROW_LENGTH,1040);glPixelStorei(GL_UNPACK_ALIGNMENT,8);
    glPixelStorei(GL_UNPACK_SKIP_ROWS,2);glPixelStorei(GL_UNPACK_SKIP_PIXELS,3);
    glPixelStorei(GL_PACK_ROW_LENGTH,1044);glPixelStorei(GL_PACK_ALIGNMENT,2);
    glPixelStorei(GL_PACK_SKIP_ROWS,4);glPixelStorei(GL_PACK_SKIP_PIXELS,1);
    pGenBuffers(2,buffers);
    pBindBuffer(GL_PIXEL_UNPACK_BUFFER,buffers[0]);pBufferData(GL_PIXEL_UNPACK_BUFFER,64,nullptr,GL_STREAM_DRAW);
    pBindBuffer(GL_PIXEL_PACK_BUFFER,buffers[1]);pBufferData(GL_PIXEL_PACK_BUFFER,64,nullptr,GL_STREAM_READ);
    check_state();
    td::hd_state=0;
    for(bool buffered:{true,false}){
        if(!buffered){
            pBindBuffer(GL_PIXEL_UNPACK_BUFFER,0);pBindBuffer(GL_PIXEL_PACK_BUFFER,0);
            buffers[0]=buffers[1]=0;
            td::hd_cache.clear();td::hd_tiles.clear();
        }
        pages();tiles();glBindTexture(GL_TEXTURE_2D,source);
        std::vector<BYTE> page(original.size());
        assert(td::hd_read_page(page.data())&&page==original);check_state();
        td::FilterPass pass;pass.source=source;
        pass.orientation(0,[]{
            check_state();
            glBegin(GL_QUADS);
            glTexCoord2f(0,0);glVertex2f(-1,-1);glTexCoord2f(1,0);glVertex2f(1,-1);
            glTexCoord2f(1,1);glVertex2f(1,1);glTexCoord2f(0,1);glVertex2f(-1,1);
            glEnd();
        });
        assert(td::hd_flip==0&&get(GL_TEXTURE_BINDING_2D)==GLint(source));
        assert(get(GL_READ_FRAMEBUFFER_BINDING)==0);
        check_state();
    }
    assert(wglMakeCurrent(nullptr,nullptr)&&delete_context_hook(rc));
    assert(!td::hd_transfer.buffer&&!td::hd_transfer.disabled&&!td::hd_transfer.map&&!td::hd_transfer.unmap);
    ReleaseDC(window,drawable);DestroyWindow(window);
    puts("HD filter pages, sparse tiles, readback and orientation preserve pixel stores and buffers.");
}
