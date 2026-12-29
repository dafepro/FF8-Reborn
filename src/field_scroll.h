#pragma once
// The game scrolls the field in whole 320x240 units. Restore the missing
// fraction once, on the same swap, after actors, masks and tiles are drawn.
namespace field_scroll {
struct Shift {int x=0,y=0;bool follow=false;};
struct Presented {unsigned frame;Shift shift;};
static Presented last_field{};
static unsigned sampled=0,corrected=0;
// Opening the report panel disables camera correction. Keep the last
// field frame shown before it opened, including an uncorrected frame.
static void observe(const Frame& f,Shift shown){
    if(f.mode!=1||f.layout()!=1){last_field={};return;}
    if(retro_panel::is_open())return;
    last_field={state_frame,shown};
    if(shown.follow)++sampled;
    if(shown.x||shown.y)++corrected;
}
#ifdef GEO_NATIVE_CAPTURE
static Shift position(const Frame& f,int width,int height,const engine_rate::field_camera::Sample& s){
    if(!s.valid||f.mode!=1||f.layout()!=1||!f.valid||f.field_movie||f.menu_edge||
       f.opening!=Frame::Opening::none||f.travel!=Frame::Travel::scene||
       width<=0||height<=0||!(std::abs(s.dx)<1&&std::abs(s.dy)<1))return {};
    return {int(std::lround(s.dx*width/320.)),int(std::lround(s.dy*height/240.)),true};
}
static Shift resolve(const Frame& f,const WideView& view){
    if(!wide_picture()||!enabled||view.menu||!view.scene_width||f.mode!=1)return {};
    const auto camera=engine_rate::field_camera::sample();
    uint8_t fade;
    if(!camera.valid||!engine_rate::quick_rematch::read(field_background::fade,fade)||fade)return {};
    return position(f,view.outer_width,view.outer_height,camera);
}
#endif
// Keep the visible frame and pillarboxes fixed. Duplicate the inside edge
// only where a small shift would uncover a strip of the native letterbox.
// The common unshifted case remains exactly one hardware blit.
static void paint(int sx,int sy,int sw,int sh,int dx,int dy,int dw,int dh,int height,Shift shift){
    const int x=dx+shift.x,y=dy+shift.y;
    const bool move=shift.x||shift.y;
    if(move){glEnable(GL_SCISSOR_TEST);glScissor(dx,0,dw,height);}
    pBlitFramebuffer(sx,sy,sx+sw,sy+sh,x,y,x+dw,y+dh,GL_COLOR_BUFFER_BIT,GL_LINEAR);
    if(!move)return;
    const int l=shift.x>0?dx:x+dw,r=l+std::abs(shift.x);
    const int b=shift.y>0?0:height+shift.y,t=b+std::abs(shift.y);
    const int u=shift.x>0?sx+1:sx+sw-2;
    const int crop=std::max(0,int(std::ceil(-dy*double(sh)/dh)));
    const int v=shift.y>0?sy+crop+1:sy+sh-crop-2;
    if(shift.x)pBlitFramebuffer(u,sy,u+1,sy+sh,l,y,r,y+dh,GL_COLOR_BUFFER_BIT,GL_LINEAR);
    if(shift.y)pBlitFramebuffer(sx,v,sx+sw,v+1,x,b,x+dw,t,GL_COLOR_BUFFER_BIT,GL_LINEAR);
    if(shift.x&&shift.y)pBlitFramebuffer(u,v,u+1,v+1,l,b,r,t,GL_COLOR_BUFFER_BIT,GL_NEAREST);
    glDisable(GL_SCISSOR_TEST);
}
}
