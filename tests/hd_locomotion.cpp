#define GEO_TEST
#include "../src/geometry.cpp"
#include <cassert>

namespace rate=geo::engine_rate;
namespace hd=rate::hd_locomotion;
namespace mem=geo::native_pose;
namespace rematch=rate::quick_rematch;
// The controlled character is the second entity, with a nonzero model slot.
// Idle has one frame. Walk straddles a guest page. All poses are synthetic.
static constexpr uint32_t list=0x10000,actor=list+rematch::stride,slot=12,model=0x11000,npc=0x11100;
static constexpr uint32_t idle=0x12000,walk=0x13ff4,run=0x15000,bytes=16;
static uint32_t pages[0x3000]{};
static std::vector<BYTE> storage(32*4096);
static unsigned used=0;
template<class T> static T& cell(uint32_t addr){
    assert(addr/4096<std::size(pages)&&(addr&4095)+sizeof(T)<=4096);
    auto& p=pages[addr/4096];
    if(!p){assert(used<32);p=uint32_t(uintptr_t(storage.data()+4096*used++));}
    return *reinterpret_cast<T*>(p+(addr&4095));
}
static void frame(uint32_t address,int angle){
    // Independent one-axis sweeps let us measure angular timing exactly.
    // The multi-axis cases compare physical matrices in field_joint_pose.
    const unsigned identity=address==idle?1:address<run?2:3;
    for(unsigned k=0;k<8;++k)cell<BYTE>(address+k)=BYTE(k*7+identity);
    for(unsigned offset:{8u,12u}){
        // The high bits are interleaved into the fourth byte.
        uint32_t packed=identity<<30;
        for(int k=0;k<3;++k){
            const int component=offset==8?(k==0?angle:k==2?256:0):(k==2?-angle:k==0?128:0);
            const auto a=unsigned(component&1023);
            packed|=(a&255)<<(k*8)|(a>>8)<<(24+2*k);
        }
        cell<uint32_t>(address+offset)=packed;
    }
}
static uint32_t poseAddress=0;
static BYTE pristine[bytes];
static int seen;
static void __cdecl draw(void*){
    BYTE pose[bytes];assert(mem::fetch(poseAddress,pose,bytes));
    // Root and metadata stay under native control, even across a cut.
    assert(!memcmp(pristine,pose,8));
    for(unsigned offset:{8u,12u}){
        BYTE* p=pose+offset;
        assert((p[3]&0xc0)==(pristine[offset+3]&0xc0));
        const int x=p[0]|((p[3]&3)<<8),y=p[1]|(((p[3]>>2)&3)<<8),z=p[2]|(((p[3]>>4)&3)<<8);
        assert(y==0);
        if(offset==8){assert(z==256);seen=x;}
        else assert(x==128&&((seen+z)&1023)==0);
    }
}
static int tick(uint32_t clip,int distance,int cursor=0,unsigned elapsed=1,bool steer=false){
    cell<uint32_t>(rate::field_frames)+=elapsed;
    cell<uint16_t>(rematch::buttons)=steer?0x1000:0;
    cell<int32_t>(actor+0x190)+=distance;
    cell<uint16_t>(model+0xc)=clip==idle?16:32;
    cell<uint16_t>(model+0x52)=uint16_t(cursor);
    cell<uint16_t>(model+0x7e)=cell<uint8_t>(actor+0x24f+(clip==idle?0:clip==walk?1:2));
    cell<uint32_t>(model+8)=clip;
    poseAddress=clip+(cursor>>4)*bytes;
    assert(mem::fetch(poseAddress,pristine,bytes));
    seen=-1;rate::pose(nullptr);
    BYTE restored[bytes];
    assert(seen>=0&&mem::fetch(poseAddress,restored,bytes)&&!memcmp(pristine,restored,bytes));
    assert(cell<uint16_t>(model+0x52)==cursor&&cell<uint32_t>(model+8)==clip);
    return seen;
}
static void cycle(uint32_t clip,int target,int stride){
    hd::reset();
    const unsigned count=hd::transitions,poses=hd::samples;
    assert(tick(idle,0)==1000);
    int before=0;
    for(int i=1;i<=6;++i){
        const int shown=tick(clip,stride,0,1,true);
        const int step=(shown-1000)&1023;
        assert(step>before&&step<=target+24);
        // Rebuilding the same pose cannot consume time or restart a blend.
        assert(tick(clip,0,0,0,true)==shown);
        before=step;
    }
    assert(before==target+24);
    for(int i=1;i<=6;++i){
        const int step=(tick(idle,0)-1000)&1023;
        assert(step<before);before=step;
    }
    assert(before==0&&hd::transitions==count+2&&hd::samples==poses+10);
}
static void brief_runs(){
    // The second run pose already matches idle. Carrying forward the
    // original 112-unit correction used to throw this joint to -83.
    frame(idle,0);frame(run,112);frame(run+bytes,0);
    hd::reset();assert(tick(idle,0)==0);
    const int first=tick(run,8192,0,1,true);
    assert(first>0&&first<16);
    assert(tick(run,8192,16,1,true)==0);
    assert(tick(idle,0)==0);

    // Release halfway between those two run poses. The stop must start
    // from the displayed joint, including when the pose is rebuilt.
    hd::reset();assert(tick(idle,0)==0);
    assert(tick(run,8192,0,1,true)==first);
    const int half=tick(run,8192,8,1,true);
    assert(half>first&&half<56&&tick(run,0,8,0,true)==half);
    int shown=tick(idle,0);
    assert(shown>0&&shown<=half&&tick(idle,0,0,0)==shown);
    for(unsigned i=1;i<hd::duration;++i){
        const int next=tick(idle,0);
        assert(next<=shown);shown=next;
    }
    assert(shown==0);

    // Repeatedly make progress, get blocked, then make progress again.
    // No authored angle lies outside [0,112], even for fractional poses.
    for(int cursor:{8,16}){
        hd::reset();assert(tick(idle,0)==0);
        for(int i=0;i<32;++i){
            assert(tick(run,8192,0,1,true)<=112);
            assert(tick(run,8192,cursor,1,true)<=112);
            assert(tick(idle,0,0,1,true)<=112);
        }
        for(unsigned i=0;i<hd::duration;++i)assert(tick(idle,0)<=112);
        assert(tick(idle,0)==0);
    }
}
static void moving_antipode(){
    // A small change in the target can cross the half-turn from idle.
    // Test both approaches. Switching arcs halfway would jump ~500 units.
    for(int start:{510,514}){
        frame(idle,0);frame(run,start);frame(run+bytes,1024-start);
        hd::reset();int before=tick(idle,0);
        for(unsigned i=0;i<hd::duration;++i){
            const int cursor=(i&1)*16;
            const int shown=tick(run,8192,cursor,1,true);
            assert(std::abs(((shown-before+512)&1023)-512)<180);
            assert(tick(run,0,cursor,0,true)==shown);
            before=shown;
        }
        assert(before==(hd::duration%2?start:1024-start));
    }
}
int main(){
    mem::guest_page_table=pages;
    rate::test=rate::field=true;rate::select(60);
    rate::pose_original=draw;
    cell<uint16_t>(engine_layout->field)=123;
    cell<uint32_t>(rate::others)=list;
    cell<uint8_t>(rate::other_count)=2;
    cell<uint16_t>(rate::player_index)=1;
    cell<uint8_t>(actor+0x256)=slot;
    cell<uint8_t>(rematch::locked)=0;
    cell<uint32_t>(rate::field_dialogue::state_ptr)=0;
    cell<uint32_t>(rate::models+slot*4)=model;
    cell<uint16_t>(model+0xe)=3;
    frame(idle,1000);frame(walk,72);frame(walk+bytes,92);frame(run,144);frame(run+bytes,164);
    assert(!geo::display_settings.hd_animations);
    assert(tick(idle,0)==1000&&tick(walk,4096)==72);
    geo::display_settings.hd_animations=true;
    cycle(walk,72,4096);cycle(run,144,8192);
    // Native half-tick sampling still moves the target. The next start
    // comes from the currently visible pose, even on a rapid reversal.
    const int first=tick(walk,4096,8);
    assert(first==1008);
    const int second=tick(walk,4096,16);
    assert(second>0&&second<32);
    const int reversed=tick(idle,0);
    assert(((second-reversed)&1023)<6&&reversed!=1000);
    const int resumed=tick(run,8192);
    assert(((resumed-reversed)&1023)<20&&resumed!=144);
    // One-tick skew between a change of motion and a change of clip.
    hd::reset();tick(idle,0);tick(idle,4096);
    assert(tick(walk,4096)!=72);
    hd::reset();tick(idle,0);
    assert(tick(run,0,0,1,true)!=144);
    assert(tick(run,8192,0,1,true)!=144);
    tick(run,8192,0,1,true);
    assert(tick(walk,4096,0,1,true)==72); // continuous travel
    // Steering may change one tick before the clip, which can change
    // one tick before actual motion. Exercise both press and release.
    hd::reset();tick(idle,0);tick(idle,0,0,1,true);tick(idle,0,0,0,true);
    assert(tick(walk,0,0,1,true)!=72);
    for(int i=0;i<6;++i)tick(walk,4096,0,1,true);
    assert(tick(walk,4096)==72&&tick(idle,4096)!=1000);
    assert(tick(idle,0)!=1000);
    // A stale or canceled press cannot affect a later stationary clip cut.
    hd::reset();tick(idle,0);tick(idle,0,0,1,true);tick(idle,0,0,1,true);
    assert(tick(run,0,0,1,true)==144);
    hd::reset();tick(idle,0);tick(idle,0,0,1,true);
    assert(tick(walk,0)==72);
    // Stationary script cuts, warps, missing ticks and identity changes.
    hd::reset();tick(idle,0);
    assert(tick(walk,0)==72&&tick(idle,0)==1000);
    assert(tick(walk,64*4096)==72&&tick(idle,0,0,2)==1000);
    ++cell<uint16_t>(engine_layout->field);
    assert(tick(run,8192)==144);
    ++cell<uint16_t>(actor+rematch::script);
    assert(tick(idle,0)==1000);
    // A shared clip is unsafe even when the other model reads a different
    // keyframe and even when the player has no existing fractional patch.
    cell<uint32_t>(rate::models)=npc;
    cell<uint32_t>(npc+8)=walk+bytes;
    cell<uint16_t>(npc+0xc)=16;cell<uint16_t>(npc+0xe)=3;
    assert(tick(walk,4096)==72);
    tick(idle,0);assert(tick(walk,4096,8)==82); // just the existing half-step
    cell<uint32_t>(rate::models)=0;
    // A failed write across a page boundary leaves both pages intact.
    tick(idle,0);
    auto& tail=mem::guest_page_cache[((walk+12)>>12)&1023];
    assert(mem::writable_guest(walk+12,4));tail.writable=false;
    assert(tick(walk,4096)==72);tail.writable=true;
    // All inactive paths cancel a partially completed blend.
    auto suspended=[&](auto change){
        hd::reset();tick(idle,0);assert(tick(walk,4096)!=72);
        change(true);assert(tick(walk,4096)==72);
        change(false);assert(tick(idle,0)==1000);
    };
    suspended([](bool on){cell<uint8_t>(rematch::locked)=on;});
    // Unknown dialogue state suspends both blending and turning.
    suspended([](bool on){cell<uint32_t>(rate::field_dialogue::state_ptr)=on?UINT32_MAX:0;});
    suspended([](bool on){cell<uint32_t>(rate::field_dialogue::state_ptr)=on?0x1f000:0;});
    cell<uint32_t>(rate::field_dialogue::state_ptr)=0x16000;
    cell<uint8_t>(0x160d3)=0;
    suspended([](bool on){cell<uint8_t>(0x160d3)=on?4:0;});
    suspended([](bool on){geo::retro_panel::open=on;});
    suspended([](bool on){rematch::match.phase=on?rematch::asking:rematch::idle;});
    suspended([](bool on){rate::field=!on;});
    suspended([](bool on){rate::select(on?30:60);});
    suspended([](bool on){assert(rate::lend(on));});
    suspended([](bool on){geo::display_settings.hd_animations=!on;});
    suspended([](bool on){engine_layout=&engine_layouts[on?1:0];});
    // A movie or different mode can interrupt a transition without a
    // player pose call in between. No queued correction may survive it.
    hd::reset();tick(idle,0);assert(tick(run,8192)!=144);
    rate::observe_field_tick(2,7);rate::observe_field_tick(1,8);
    assert(tick(idle,0)==1000);
    // Keep the ambiguous-selector fallback above, then use the normal
    // field's distinct idle, walk and run selectors for the tap regressions.
    cell<uint8_t>(actor+0x24f)=0;cell<uint8_t>(actor+0x250)=1;cell<uint8_t>(actor+0x251)=2;
    brief_runs();
    moving_antipode();
    puts("Field idle/walk/run starts, stops, wrap, reversals, clip sharing, cancellation and restoration passed.");
}
