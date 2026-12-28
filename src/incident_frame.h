#pragma once

// Included in namespace geo. Keep one game frame on the GPU while the menu
// is open. Read it back only when the player requests a local report.
namespace incident_frame {
static Surface frame;
static bool ready=false;
static void invalidate(){ready=false;}
static void context_lost(){invalidate();frame={};}
static bool on_render_thread(){
    return loaded&&GetCurrentThreadId()==thread&&context&&wglGetCurrentContext()==context;
}
static void capture(int w,int h) noexcept {
    invalidate();
    if(w<=0||h<=0||w>8192||h>8192||!on_render_thread())return;
    const double scale=std::min({1.,1920./w,1080./h});
    const int cw=std::max(1,int(std::lround(w*scale))),ch=std::max(1,int(std::lround(h*scale)));
    clear_foreign_errors("local report frame");
    try{
        resize(frame,cw,ch,false);
        // A failed reallocation can leave a complete attachment of the old size.
        if(glGetError()!=GL_NO_ERROR){release(frame);return;}
        {
            retro_display::TargetState state(0,false);
            pBindFramebuffer(GL_DRAW_FRAMEBUFFER,frame.fbo);
            pBlitFramebuffer(0,0,w,h,0,0,cw,ch,GL_COLOR_BUFFER_BIT,GL_LINEAR);
        }
        ready=glGetError()==GL_NO_ERROR;
    }catch(...){
        release(frame);
        clear_foreign_errors("local report frame cleanup");
    }
}
static std::vector<unsigned char> bmp() noexcept {
    if(!ready||!on_render_thread())return {};
    // OpenGL and a positive-height BMP both start with the bottom row.
    // Ask for BGR with four-byte row alignment, including at odd widths.
    BITMAPFILEHEADER file{};
    BITMAPINFOHEADER info{};
    static_assert(sizeof(file)==14&&sizeof(info)==40);
    const DWORD stride=(frame.w*3+3)&~3;
    info.biSize=sizeof(info);info.biWidth=frame.w;info.biHeight=frame.h;
    info.biPlanes=1;info.biBitCount=24;info.biCompression=BI_RGB;
    info.biSizeImage=stride*frame.h;
    file.bfType=0x4d42;file.bfOffBits=sizeof(file)+sizeof(info);
    file.bfSize=file.bfOffBits+info.biSizeImage;
    std::vector<unsigned char> bytes;
    try{bytes.resize(file.bfSize);}catch(...){return {};}
    memcpy(bytes.data(),&file,sizeof(file));
    memcpy(bytes.data()+sizeof(file),&info,sizeof(info));
    clear_foreign_errors("local report readback");
    const GLint previous=bound_framebuffer(GL_READ_FRAMEBUFFER_BINDING);
    pBindFramebuffer(GL_READ_FRAMEBUFFER,frame.fbo);
    {
        PixelTransferGuard transfer;
        glPixelStorei(GL_PACK_ALIGNMENT,4);
        glReadPixels(0,0,frame.w,frame.h,GL_BGR,GL_UNSIGNED_BYTE,bytes.data()+file.bfOffBits);
    }
    pBindFramebuffer(GL_READ_FRAMEBUFFER,previous);
    if(glGetError()!=GL_NO_ERROR)return {};
    return bytes;
}
} // namespace incident_frame
