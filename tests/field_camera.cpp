#define GEO_TEST
#include "../src/geometry.cpp"
#include <cassert>

namespace rate=geo::engine_rate;
namespace camera=rate::field_camera;
namespace rematch=rate::quick_rematch;
static constexpr uint32_t scene=0x10000,sp=0x14000,slot=camera::record(1);
static uint32_t pages[0x3000]{},cpu[24]{};
static std::vector<BYTE> storage(16*4096);
static unsigned used=0,calls=0;
template<class T> static T& cell(uint32_t address){
    assert(address/4096<std::size(pages)&&(address&4095)+sizeof(T)<=4096);
    auto& p=pages[address/4096];
    if(!p){assert(used<16);p=uint32_t(uintptr_t(storage.data()+4096*used++));}
    return *reinterpret_cast<T*>(p+(address&4095));
}
static int16_t x,y;
static void __cdecl native_project(void* context){
    assert(context==cpu);++calls;
    cpu[0]=0x12345678;cpu[0x2c/4]+=4;
    cell<int16_t>(sp+0x5c)=x;cell<int16_t>(sp+0x5e)=y;
}
static void capture(int a,int b,unsigned layer=1){
    x=int16_t(a);y=int16_t(b);
    cpu[0x28/4]=layer;cpu[0x34/4]=camera::record(layer)+12;
    cpu[0x2c/4]=sp-4;
    const unsigned before=calls;
    camera::projection.hook(cpu);
    assert(calls==before+1&&cpu[0]==0x12345678&&cpu[0x2c/4]==sp);
    assert(cell<int16_t>(sp+0x5c)==a&&cell<int16_t>(sp+0x5e)==b);
}
static void settle(int a,int b){
    cell<int16_t>(slot+8)=int16_t(a);cell<int16_t>(slot+10)=int16_t(b);
}
int main(){
    geo::native_pose::guest_page_table=pages;
    rate::test=rate::field=true;rate::select(60);
    *camera::projection.original=native_project;
    cell<uint16_t>(engine_layout->field)=690;
    cell<uint8_t>(camera::camera_slot)=1;
    cell<uint32_t>(camera::scene_ptr)=scene;
    cell<uint8_t>(slot+1)=2;
    cell<uint16_t>(rate::player_index)=2;
    auto& frame=cell<uint32_t>(rate::field_frames);
    frame=400;
    auto& lock=cell<uint8_t>(rematch::locked);
    auto& flags=cell<uint8_t>(0x1d9cec9);
    auto& alternate=cell<uint8_t>(0x1dc307e);
    cell<uint32_t>(rate::field_dialogue::state_ptr)=0x15000;
    auto& windows=cell<uint8_t>(0x150d3);
    // Camera 1, margins of 5 horizontally and 3 vertically, truncating
    // odd dimensions. Native limits are X [-95,75], Y [-37,57].
    cell<int16_t>(scene+0x1c)=-40;cell<int16_t>(scene+0x1e)=60;
    cell<int16_t>(scene+0x20)=80;cell<int16_t>(scene+0x22)=-100;
    cell<int16_t>(scene+0x56)=7;cell<int16_t>(scene+0x58)=11;
    capture(13,-9);settle(1,-1);assert(!camera::sample().valid);
    camera::installed=true;
    // Switching back to widescreen cannot reuse a projection recorded in 4:3.
    geo::display_settings.wide=false;capture(13,-9);
    geo::display_settings.wide=true;assert(!camera::sample().valid);
    geo::window_wide=false;capture(13,-9);
    geo::window_wide=true;assert(!camera::sample().valid);
    geo::enabled=false;capture(13,-9);
    geo::enabled=true;assert(!camera::sample().valid);
    for(int a=-15;a<=15;++a)for(int b=-15;b<=15;++b){
        capture(a,b);settle(a/8,b/8);
        auto s=camera::sample();
        assert(s.valid&&s.field_id==690&&s.slot==1&&s.tick==400);
        assert(s.raw_x==a&&s.raw_y==b&&s.x==a/8&&s.y==b/8);
        assert(s.dx==-(a%8)/8.f&&s.dy==(b%8)/8.f);
    }
    capture(13,-9);settle(1,-1);capture(0,0,2);
    ++frame;++geo::state_frame;
    assert(camera::sample().dx==-.625f&&camera::sample().dy==-.125f);
    ++frame;assert(!camera::sample().valid);
    capture(13,-9);geo::state_frame+=2;assert(!camera::sample().valid);
    capture(13,-9);settle(2,-1);assert(!camera::sample().valid);
    capture(603,-399);settle(75,-37);
    auto s=camera::sample();assert(s.valid&&!s.dx&&!s.dy);
    capture(-820,9);settle(-95,1);s=camera::sample();assert(s.valid&&!s.dx&&s.dy==.125f);
    cell<int16_t>(scene+0x20)=5;cell<int16_t>(scene+0x22)=-5;
    capture(-5,461);settle(0,57);s=camera::sample();assert(s.valid&&!s.dx&&!s.dy);
    cell<int16_t>(scene+0x20)=3;
    capture(-5,-19);settle(0,-2);s=camera::sample();assert(s.valid&&!s.dx&&s.dy==-.375f);
    lock=1;assert(!camera::sample().valid);lock=0;
    windows=1;assert(!camera::sample().valid);windows=0;
    flags=2;assert(camera::sample().valid);
    alternate=1;assert(!camera::sample().valid);
    flags=0;assert(camera::sample().valid);
    cell<uint16_t>(engine_layout->field)=691;assert(!camera::sample().valid);
    cell<uint16_t>(engine_layout->field)=690;
    cell<uint8_t>(camera::camera_slot)=0;assert(!camera::sample().valid);
    cell<uint8_t>(camera::camera_slot)=1;
    cell<uint8_t>(slot+1)=1;assert(!camera::sample().valid);
    cell<uint8_t>(slot+1)=2;
    assert(camera::sample().valid);
    camera::reset();assert(!camera::sample().valid);
    rate::select(30);capture(-5,461);assert(!camera::sample().valid);
    rate::select(60);rate::lend(true);capture(-5,461);assert(!camera::sample().valid);
    rate::lend(false);capture(-5,461);settle(0,57);assert(camera::sample().valid);
}
