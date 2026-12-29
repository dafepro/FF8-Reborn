#pragma once
// Included in engine_rate. Only observe the direct EFIGS follow branch.
// Scripted pans use separate projection sites. Never alter the guest camera.
namespace field_camera {
static bool installed=false;
static void (__cdecl *original)(void*)=nullptr;
struct Sample {
    bool valid;
    uint32_t tick;
    uint16_t field_id;
    uint8_t slot;
    int16_t raw_x,raw_y,x,y;
    float dx,dy; // 320x240 screen units, GL positive right and up
};
struct Capture {
    Sample pose;
    uint32_t scene,frame;
    uint8_t target;
};
static Capture last{};
static void reset(){last={};}
static constexpr uint32_t camera_slot=0x1ce4906,scene_ptr=0x1cdc744,slots=0x1ce4780;
static constexpr uint32_t record(unsigned i){return slots+28*i;}
static bool enabled_now(){
    return installed&&efigs()&&active()&&stage==3&&!retro_panel::is_open()&&!quick_rematch::capturing();
}
static bool controlled(uint8_t target){
    uint16_t player;
    uint8_t lock,windows;
    uint32_t dialogue;
    using quick_rematch::read;
    return target<32&&read(player_index,player)&&player==target&&
        read(quick_rematch::locked,lock)&&!lock&&read(field_dialogue::state_ptr,dialogue)&&
        (!dialogue||(dialogue<=UINT32_MAX-0xd4&&read(dialogue+0xd3,windows)&&!windows));
}
static bool scroll_enabled(){
    // The field compositor bypasses the scroll slots on the alternate
    // path selected by 867BC0 at 288F0E.
    uint8_t flags,alternate;
    using quick_rematch::read;
    return read(0x1d9cec9,flags)&&(!(flags&2)||(read(0x1dc307e,alternate)&&!alternate));
}
static void __cdecl project(void* cpu){
    original(cpu);
    if(!enabled_now()){reset();return;}
    using quick_rematch::read;
    // Several layers can run this branch. Only the active camera writes
    // the projected pair to its slot (288BBD..288C2F), the others write 0.
    const auto* regs=static_cast<const uint32_t*>(cpu);
    const uint32_t slot=regs[0x28/4],sp=regs[0x2c/4];
    uint8_t active_slot;
    if(slot>1||!read(camera_slot,active_slot)||active_slot!=slot)return;
    reset();
    // The native caller restores 0x20 stack bytes and reads two signed
    // words at +0x3c/+0x3e. Its divisions by 8 truncate towards zero.
    int16_t raw[2];
    if(regs[0x34/4]!=record(slot)+12||!sp||sp>UINT32_MAX-0x5f||
       !read(sp+0x5c,raw)||!read(scene_ptr,last.scene)||!last.scene||
       !read(record(slot)+1,last.target)||!controlled(last.target)||
       !read(engine_layout->field,last.pose.field_id)||!read(field_frames,last.pose.tick))return;
    last.frame=state_frame;
    last.pose.slot=active_slot;
    last.pose.raw_x=raw[0];last.pose.raw_y=raw[1];last.pose.valid=true;
}
static constexpr Site projection={0x288aa9,0xa130a0,project,&original};
static Sample sample(){
    using quick_rematch::read;
    Sample s=last.pose;
    if(!s.valid||!enabled_now()||state_frame-last.frame>1)return {};
    uint32_t tick,scene;
    uint16_t id;
    uint8_t slot,target;
    if(!read(field_frames,tick)||tick-s.tick>1||!read(engine_layout->field,id)||id!=s.field_id||
       !read(camera_slot,slot)||slot!=s.slot||!read(scene_ptr,scene)||scene!=last.scene||
       scene>UINT32_MAX-0x5b||!read(record(slot)+1,target)||target!=last.target||
       !controlled(target)||!scroll_enabled())return {};
    // 287230 uses the selected camera's rectangle and the base viewport.
    // Clamp the fraction too, including when a whole axis cannot scroll.
    int16_t rect[4],view[4],xy[2];
    if(!read(scene+0x14+slot*8,rect)||!read(scene+0x54,view)||!read(record(slot)+8,xy))return {};
    const int hx=(view[2]-view[3])/2,hy=(view[1]-view[0])/2;
    // Native clamps against the maximum first, then the minimum. A
    // viewport larger than the field locks just that axis at the minimum.
    const int left=rect[3]+hx,right=std::max(left,rect[2]-hx);
    const int top=rect[0]+hy,bottom=std::max(top,rect[1]-hy);
    if(std::clamp(s.raw_x/8,left,right)!=xy[0]||
       std::clamp(s.raw_y/8,top,bottom)!=xy[1])return {};
    s.x=xy[0];s.y=xy[1];
    s.dx=s.x-std::clamp(s.raw_x/8.f,float(left),float(right));
    s.dy=std::clamp(s.raw_y/8.f,float(top),float(bottom))-s.y;
    return s;
}
}
