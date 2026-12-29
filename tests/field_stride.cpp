#define GEO_TEST
#include "../src/geometry.cpp"
#include <cassert>

namespace rate=geo::engine_rate;
namespace hd=rate::hd_locomotion;
namespace contact=rate::field_contact;
namespace rematch=rate::quick_rematch;
static constexpr uint32_t list=0x10000,actor=list+rematch::stride,model=0x11000,npc=0x11100;
static constexpr uint32_t idle=0x12000,run=0x13000,bytes=12;
static constexpr int poses[]={16,48,80,48};
static uint32_t pages[0x3000]{};
static std::vector<BYTE> storage(24*4096);
static unsigned used=0;
template<class T> static T& cell(uint32_t address){
    assert(address/4096<std::size(pages)&&(address&4095)+sizeof(T)<=4096);
    auto& p=pages[address/4096];
    if(!p){assert(used<24);p=uint32_t(uintptr_t(storage.data()+4096*used++));}
    return *reinterpret_cast<T*>(p+(address&4095));
}

static int seen;
static void __cdecl draw(void*){
    uint32_t data=cell<uint32_t>(model+8);
    uint16_t cursor=cell<uint16_t>(model+0x52);
    uint32_t frame=data+(cursor>>4)*bytes;
    assert(cell<uint16_t>(frame)==(data==run?43:17)); // unmodified root
    assert(cell<BYTE>(frame+11)==(data==run?0xc0:0x40));
    seen=cell<BYTE>(frame+8);
}
static int tick(bool moving,int cursor=0,bool held=true,bool hit=false,bool duplicate=false){
    auto& frame=cell<uint32_t>(rate::field_frames);
    if(!duplicate){
        ++frame;
        if(moving)cell<int32_t>(actor+0x190)+=4096;
        if(hit)contact::hit={actor,frame,27};
    }
    cell<uint16_t>(rematch::buttons)=held?0x1000:0;
    cell<uint32_t>(model+8)=moving?run:idle;
    cell<uint16_t>(model+0x7e)=moving?2:0;
    cell<uint16_t>(model+0xc)=moving?64:16;
    cell<uint16_t>(model+0x52)=uint16_t(cursor);
    seen=-1;
    rate::pose(nullptr);
    assert(seen>=0&&cell<uint16_t>(model+0x52)==cursor);
    for(unsigned i=0;i<4;++i)assert(cell<BYTE>(run+i*bytes+8)==poses[i]);
    assert(cell<BYTE>(idle+8)==0&&cell<uint16_t>(npc+0x52)==13);
    return seen;
}
static int stride(int phase){
    int i=(phase>>4)&3;
    return poses[i]+(poses[(i+1)&3]-poses[i])*(phase&15)/16;
}
static void start(){
    hd::reset();contact::reset();tick(false,0,false);
    for(int t=0;t<=8;++t)tick(true,(8*t)&63);
    assert(seen==poses[0]);
}
int main(){
    geo::native_pose::guest_page_table=pages;
    rate::test=rate::field=true;rate::select(60);
    geo::display_settings.hd_animations=true;rate::pose_original=draw;
    cell<uint16_t>(engine_layout->field)=27;
    cell<uint32_t>(rate::others)=list;cell<uint8_t>(rate::other_count)=2;
    cell<uint16_t>(rate::player_index)=1;cell<uint8_t>(actor+0x256)=7;
    cell<uint8_t>(rematch::locked)=0;
    cell<uint32_t>(rate::field_dialogue::state_ptr)=0;
    cell<BYTE>(actor+0x250)=1;cell<BYTE>(actor+0x251)=2;
    cell<int16_t>(actor+0x208)=8;
    cell<uint32_t>(rate::models+7*4)=model;cell<uint16_t>(model+0xe)=2;
    cell<uint32_t>(rate::models)=npc;cell<uint16_t>(npc+0x52)=13;
    cell<uint16_t>(idle)=17;cell<BYTE>(idle+11)=0x40;
    for(unsigned i=0;i<4;++i){
        uint32_t frame=run+i*bytes;
        cell<uint16_t>(frame)=43;cell<BYTE>(frame+8)=BYTE(poses[i]);cell<BYTE>(frame+11)=0xc0;
    }
    start();
    const unsigned transitions=hd::transitions,pauses=hd::pauses,resumes=hd::resumes;
    // Held against the back of a walking NPC. The native run clip is
    // repeatedly reset. Advance only on successful steps, including wrap.
    int phase=0;
    for(int i=0;i<100;++i){
        for(int j=0;j<3;++j){
            assert(tick(false,0,true,true)==stride(phase));
            assert(tick(false,0,true,true,true)==stride(phase));
        }
        phase=(phase+8)&63;
        assert(tick(true,8)==stride(phase));
        assert(tick(true,8,true,false,true)==stride(phase));
    }
    assert(hd::pauses==pauses+300&&hd::resumes==resumes+100&&hd::transitions==transitions);
    // Walking free again keeps the native cadence, without a reset.
    for(int t=1;t<=20;++t){
        phase=(phase+8)&63;
        assert(tick(true,(8+8*t)&63)==stride(phase));
    }
    assert(tick(false,0,true,true)==stride(phase));
    assert(tick(false,0,false,true)<stride(phase));
    for(unsigned i=0;i<hd::duration;++i)tick(false,0,false);
    assert(seen==0&&hd::transitions==transitions+1);
    // Persistent obstruction settles once. Wall and non-contact stops
    // get ordinary stop blends without the NPC hold.
    start();
    for(unsigned i=0;i<hd::Stride::max_pause;++i)assert(tick(false,0,true,true)==poses[0]);
    for(unsigned i=0;i<hd::duration;++i)tick(false,0,true,true);
    assert(seen==0&&hd::history.stride.blocked==0);
    start();assert(tick(false)<poses[0]&&!hd::history.stride.blocked);
    start();assert(tick(false,0,true,true)==poses[0]);
    cell<uint16_t>(engine_layout->field)=28;
    assert(tick(false)==0);cell<uint16_t>(engine_layout->field)=27;
    // A validated analog request can precede the pose without leaving
    // D-pad bits. It cannot turn an actual release into a held direction.
    start();
    ++cell<uint32_t>(rate::field_frames);
    assert(rate::field_steering::resolve(actor+0x23f,0,{10000,30000})==243);
    --cell<uint32_t>(rate::field_frames);
    assert(tick(false,0,false,true)==poses[0]&&hd::history.stride.blocked==1);
    assert(tick(false,0,false,true)<poses[0]&&!hd::history.stride.blocked);
    // A shared clip must never receive the held pose.
    start();cell<uint32_t>(npc+8)=idle;
    cell<uint16_t>(npc+0xc)=16;cell<uint16_t>(npc+0xe)=2;
    assert(tick(false,0,true,true)==0);
    puts("NPC following, interrupted strides, release, prolonged block, field cut and shared pose passed.");
}
