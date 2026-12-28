#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#ifdef GEO_NATIVE_CAPTURE
#define GEO_TEST
#include "../src/geometry.cpp"
namespace quick_rewards=geo::engine_rate::quick_rewards;
#else
using BYTE=unsigned char;
#include "../src/quick_rewards.h"
#endif

// Model the EFIGS trade page independently of the implementation. Compare
// the entire page, including the surrounding bytes and the player's hand.
using Page=std::array<BYTE,4096>;
constexpr uint32_t page=0x1dcd000;
constexpr unsigned active=0x6f0,controllers=0x78c,result=0x7b4,queue=0x7c0,player=0x7d0;
constexpr unsigned seen=0x7bc,cards=0x7d8,driver=0xa18,transfer=0xa54;
static_assert(page+active==quick_rewards::base && active+quick_rewards::size<=4096);

static void check(bool ok,const char* message){
    if(!ok){std::fprintf(stderr,"Quick rewards failed: %s\n",message);std::exit(1);}
}
static void put(Page& data,unsigned at,uint32_t value){
    std::memcpy(data.data()+at,&value,sizeof(value));
}
static unsigned slot(unsigned side,unsigned i){return cards+(5*side+i)*0x20;}

static Page trade(unsigned side,unsigned prizes,BYTE timer){
    Page data;
    data.fill(0xa5);
    put(data,active,page+queue);
    put(data,queue,page+driver);
    put(data,queue+4,page+transfer);
    put(data,queue+8,page+driver);
    put(data,queue+12,0x00040014);
    const uint32_t callbacks[]={0x535320,0x534dd0,0x5352f0,0x535ae0};
    for(unsigned i=0;i<4;++i){
        const unsigned task=driver+i*0x14;
        put(data,task,1);
        put(data,task+4,i==3?0:page+task+0x14);
        put(data,task+8,callbacks[i]);
    }
    data[driver+12]=2;
    data[driver+13]=1;
    data[transfer+12]=1;
    data[transfer+13]=1;
    data[transfer+14]=BYTE(side);
    data[transfer+15]=0;
    put(data,player,side);
    data[controllers+side]=2;
    data[controllers+(side^1)]=3;
    data[result]=0;
    put(data,seen,0);
    for(unsigned i=0;i<5;++i){
        const unsigned ours=slot(side,i),theirs=slot(side^1,i);
        // Direct can send some of our own cards away even after a win.
        data[ours]=BYTE(i);
        data[ours+10]=BYTE(side^(i&1));
        data[theirs]=BYTE(109-i);
        const bool won=(prizes&(1u<<i))!=0;
        data[theirs+10]=BYTE(won?side:side^1);
        for(unsigned card:{ours,theirs}){
            put(data,card+4,1);
            data[card+8]=data[card+9]=0;
        }
        if(won&&!data[transfer+15]){
            data[transfer+15]=BYTE(i+1);
            data[theirs+8]=3;
            data[theirs+9]=timer;
        }
    }
    return data;
}

static void reject(Page data,const char* reason){
    const Page before=data;
    check(!quick_rewards::collect(data.data()+active),reason);
    check(data==before,"rejected trade changed memory");
}
static void accepted(unsigned side,unsigned prizes,BYTE timer){
    Page data=trade(side,prizes,timer);
    Page expected=data;
    expected[seen]=1;
    expected[transfer+15]=5;
    for(unsigned i=0;i<5;++i)if(prizes&(1u<<i)){
        const unsigned card=slot(side^1,i);
        expected[card+8]=3;
        expected[card+9]=47;
    }
    check(quick_rewards::collect(data.data()+active),"valid trade refused");
    check(data==expected,"only incoming animation bytes, receipt and scan cursor may change");
    reject(data,"processed a reward twice");
}
static void invalid(unsigned side){
    reject(trade(side,0,0),"no incoming cards");
    // The second card is the first prize. The last card is the other prize.
    const Page valid=trade(side,0b10010,0);
    Page stale=valid;
    put(stale,0x768,page+queue);put(stale,active,0x1dcdc50);
    reject(stale,"legacy queue was mistaken for a live trade");
    const unsigned first=slot(side^1,1),last=slot(side^1,4);
    auto bad=[&](unsigned at,unsigned value,const char* reason){
        Page data=valid;
        data[at]=BYTE(value);
        reject(data,reason);
    };
    for(unsigned at:{active,queue,queue+4,queue+8,queue+12,queue+14,driver+8,transfer+8,
                     driver+4,driver+0x14+8,driver+0x28+4,transfer+4})
        bad(at,valid[at]^1,"unrecognized list or task");
    bad(seen,1,"receipt already seen");
    bad(driver+13,0,"driver still starting");
    bad(driver,0,"inactive driver");
    bad(transfer,0,"inactive transfer");
    for(unsigned value=0;value<256;++value){
        if(value!=0)bad(result,value,"not a win");
        if(value!=2)bad(driver+12,value,"driver outside transfer");
        if(value!=1)bad(transfer+12,value,"wrong transfer stage");
        if(value!=1)bad(transfer+13,value,"transfer not waiting");
        if(value!=2)bad(transfer+15,value,"stale or invalid cursor");
        if(value>1)bad(first+9,value,"animation already in progress");
    }
    bad(player,2,"invalid player");
    bad(player+1,1,"invalid high byte of player");
    bad(controllers+side,3,"computer vs computer");
    bad(controllers+(side^1),2,"human vs human");
    bad(transfer+14,side^1,"wrong receiving side");
    bad(first+8,0,"first prize still idle");
    bad(first+8,4,"outgoing animation");
    bad(last+8,3,"another prize already queued");
    bad(last,110,"invalid card ID after valid prize");
    bad(last+4,2,"inactive prize");
    bad(last+10,2,"invalid ownership after valid prize");
    bad(slot(side^1,3)+4,0,"inactive non-prize");
}
#ifdef GEO_NATIVE_CAPTURE
static void __cdecl count_tick(void* context){++*static_cast<int*>(context);}
static void limiter(){
    // As in deck_native_fields, provide only the two pages used by this path.
    std::vector<BYTE> module(0x18b0000);
    BYTE mode[4096]{};
    Page data;
    geo::engine=reinterpret_cast<HMODULE>(module.data());
    auto table=reinterpret_cast<DWORD*>(module.data()+engine_layout->guest_pages);
    table[engine_layout->mode>>12]=DWORD(uintptr_t(mode));
    table[page>>12]=DWORD(uintptr_t(data.data()));
    geo::engine_rate::battle_limiter_original=count_tick;
    geo::display_settings.wide=false;
    for(int scene:{1,2,3,6,8})for(int stage:{0,2}){
        if(scene!=8&&stage)continue; // Stage 2 combat needs a real renderer.
        geo::engine_rate::battle_stage=stage;
        mode[engine_layout->mode&4095]=BYTE(scene);
        for(unsigned mask=0;mask<8;++mask){
            geo::enabled=(mask&1)!=0;
            geo::display_settings.engine_ready=(mask&2)!=0;
            geo::display_settings.quick_rewards=(mask&4)!=0;
            data=trade(1,31,0);
            auto expected=data;
            if(mask==7&&scene==8)check(quick_rewards::collect(expected.data()+active),"expected trade");
            int calls=0;
            geo::native_pose::guest_pages_begin_frame();
            geo::engine_rate::battle_limiter(&calls);
            check(data==expected&&calls==1,"scene, setting or limiter mismatch");
        }
    }
    // v1.7.6 also runs the frame limiter on JP. Even a page matching the
    // EFIGS trade data at the EFIGS address must stay untouched there.
    engine_layout=&engine_layouts[1];
    table=reinterpret_cast<DWORD*>(module.data()+engine_layout->guest_pages);
    table[engine_layout->mode>>12]=DWORD(uintptr_t(mode));
    table[page>>12]=DWORD(uintptr_t(data.data()));
    mode[engine_layout->mode&4095]=8;
    geo::enabled=geo::display_settings.engine_ready=geo::display_settings.quick_rewards=true;
    data=trade(1,31,0);
    const auto original=data;
    int calls=0;
    geo::native_pose::guest_pages_begin_frame();
    geo::engine_rate::battle_limiter(&calls);
    check(data==original&&calls==1,"JP must use the native trade limiter");
    engine_layout=&engine_layouts[0];
    geo::engine=nullptr;
}
#endif
int main(){
    check(!quick_rewards::collect(nullptr),"missing state");
    for(unsigned side=0;side<2;++side){
        for(unsigned prizes=1;prizes<32;++prizes)
            for(BYTE timer=0;timer<=1;++timer)accepted(side,prizes,timer);
        invalid(side);
    }
#ifdef GEO_NATIVE_CAPTURE
    limiter();
#endif
    std::puts("Quick rewards passed for both hands, every prize subset and both starting ticks.");
}
