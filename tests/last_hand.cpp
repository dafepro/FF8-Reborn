#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef _WIN32
#define __cdecl
#endif
using BYTE=unsigned char;
using Callback=void(__cdecl*)(void*);
struct Site {uint32_t call,target;Callback hook;Callback* original;};
static bool enabled=true;
static int mode=8;
static int game_mode(){return mode;}
static struct {bool engine_ready=true,reuse_hand=true;} display_settings;
namespace retro_panel {static bool open;static bool is_open(){return open;}}
namespace qol_notice {static unsigned messages;static void show(const wchar_t*){++messages;}}

// Four guest pages: table, picker, input and stock. The real game is
// responsible for changes to the hand, card counts and selection stage.
using Pages=std::array<std::array<BYTE,4096>,4>;
static Pages pages,observed;
static uint32_t missing;
namespace native_pose {
static void* writable_guest(uint32_t at,size_t n){
    if(at==missing)return nullptr;
    constexpr unsigned bases[]={0x1dcd,0x1dce,0x1dee,0x1cfe};
    for(unsigned i=0;i<4;++i)if((at>>12)==bases[i]&&(at&4095)+n<=4096)
        return pages[i].data()+(at&4095);
    return nullptr;
}
static bool fetch(uint32_t at,void* out,size_t n){
    const void* src=writable_guest(at,n);
    if(!src)return false;
    memcpy(out,src,n);
    return true;
}
}
#include "../src/last_hand.h"

static constexpr last_hand::Hand hand={0,77,76,0,109};
static void put(BYTE* at,uint32_t value){memcpy(at,&value,4);}
static BYTE *table=pages[0].data()+0x6f0,*task=pages[1].data()+0xd0,*queue=pages[1].data()+0x2b0,
            *controllers=pages[0].data()+0x78c,*rules=pages[0].data()+0x794,*hands=pages[0].data()+0x76c,
            *count=pages[1].data()+0x2cc,*buttons=pages[2].data()+0x688,*stock=pages[3].data()+0xf38;
static BYTE* picks;
static void prepare(unsigned side){
    pages={};
    put(table,0x1dce0e8);put(rules,0x87);
    controllers[side]=2;controllers[side^1]=3;
    std::fill_n(hands,10,255);
    picks=hands+side*5;
    put(task,1);put(task+8,0x537380);
    task[16]=task[17]=1;task[18]=BYTE(side);
    for(int i=0;i<3;++i)put(queue+4*i,0x1dce0d0);
    put(queue+12,0x10014);
    put(pages[1].data()+0x434,38);
    stock[0]=130;stock[76]=129;stock[77]=stock[109]=240;
    stock[110]=stock[114]=1;
}
static void __cdecl original(void* calls){
    ++*static_cast<unsigned*>(calls);
    observed=pages;
}
namespace picker=last_hand;
static void tick(unsigned press=0,int card=-1,bool consume=false,unsigned repeat=0,bool warning=false){
    buttons[0]=BYTE(press);buttons[1]=BYTE(press>>8);
    buttons[8]=BYTE(repeat);buttons[9]=BYTE(repeat>>8);
    buttons[16]=BYTE(press|repeat);buttons[17]=BYTE((press|repeat)>>8);
    Pages after=pages;
    if(consume){
        auto* b=after[2].data()+0x688;
        b[0]=b[1]=b[8]=b[9]=0;
    }
    Pages expected=after;
    if(card>=0){
        put(expected[1].data()+0x434,card);
        expected[2][0x688]=0x40;
    }
    unsigned calls=0;
    qol_notice::messages=0;
    picker::site.hook(&calls);
    assert(calls==1&&observed==expected&&pages==after);
    assert(qol_notice::messages==unsigned(warning));
}
static void start(unsigned side=0){
    picker::tick(1);
    prepare(side);
    picker::tick(8);
}
static void redraw(){
    picker::tick(8); // Each attempted presentation invalidates the last one.
    assert(!picker::memory.shown);
    picker::presented();
}
static void show(unsigned side=0){
    start(side);
    // Opening the menu swallows any button left over from the previous screen.
    tick(0x40,-1,true,0x40);
    assert(picker::menu_open()&&!picker::memory.manual&&!picker::memory.shown);
    redraw();
    tick(0,-1,true,0x40);
    assert(picker::menu_open()&&!picker::memory.manual);
    redraw();
}
static void reuse(unsigned side){
    picker::memory={};
    start(side^1);
    tick(0x40);
    assert(!picker::menu_open());
    std::copy(hand.begin(),hand.end(),picks);put(count,5);
    task[16]=2;tick();assert(!picker::memory.saved);
    task[16]=3;tick();assert(picker::memory.saved&&picker::memory.hand==hand);
    show(side);
    for(unsigned i=0;i<5;++i){
        tick(i==0?(side?0x80:0x40):0,hand[i],true,0x40);
        assert(!picker::menu_open());
        picks[i]=hand[i];put(count,i+1);
        if(hand[i]<77)--stock[hand[i]];else stock[hand[i]]=38;
    }
    task[16]=2;tick();tick(0x10); // The game still owns final confirmation.
    prepare(side);tick(0x40);
    assert(!picker::menu_open()); // No second prompt when editing a hand.
}
int main(){
    *picker::site.original=original;
    reuse(0);reuse(1);
    for(unsigned direction:{0x1000,0x2000,0x4000,0x8000}){
        show();
        tick(direction,-1,true,direction);
        assert(picker::menu_open()&&picker::memory.manual);
        redraw();
        tick(0,-1,true,direction);
        assert(picker::memory.manual); // No repeat toggles while held.
        tick(0x40,-1,true,0x40);
        assert(!picker::menu_open());
        tick(0x40); // Native manual selection receives the next fresh press.
    }
    show();tick(0x10,-1,true,0x10);tick(0x40);
    assert(!picker::menu_open());
    show();tick(0x4000,-1,true);redraw();tick(0x1000,-1,true);
    assert(!picker::memory.manual);
    retro_panel::open=true;
    for(int i=0;i<20;++i)tick(0x40,-1,true);
    assert(picker::menu_open());
    retro_panel::open=false;tick(0x40,-1,true); // Ignore a stale press after closing.
    redraw();tick(0x40,0,true);
    start();for(int i=0;i<9;++i)tick();
    assert(!picker::menu_open());tick(0x40); // Overlay unavailable.
    show();
    for(int i=0;i<100;++i){
        tick(0,-1,true);tick(0,-1,true);tick(0,-1,true);
        redraw(); // Healthy display, even with multiple logic ticks per frame.
    }
    assert(picker::menu_open());
    picker::tick(8); // A draw failed after the menu was visible.
    tick(0x40,-1,true);tick(0x1000,-1,true);
    assert(!picker::memory.manual&&picker::menu_open());
    redraw();tick(0x40,0,true);
    show();
    for(int i=0;i<8;++i){picker::tick(8);tick(0x40,-1,true);}
    tick(0x40); // Native input passes through on the first timeout tick.
    assert(!picker::menu_open()&&!picker::memory.next);
    show();
    for(int i=0;i<100;++i)tick(); // No presentations at all.
    tick(0x40);assert(!picker::menu_open()&&!picker::memory.next);
    for(unsigned id:{0,76,77,109,110,114}){
        start();--stock[id];tick(0,-1,false,0,true);
        assert(!picker::menu_open());tick(0x40);
    }
    assert(!picker::available({77,77,0,0,76},0,stock));
    assert(!picker::available({0,76,77,109,110},0,stock));
    show();mode=1;tick(0x40);mode=8;
    assert(!picker::menu_open());
    for(bool* flag:{&enabled,&display_settings.engine_ready,&display_settings.reuse_hand}){
        show();*flag=false;tick(0x40);*flag=true;assert(!picker::menu_open());
    }
    for(unsigned address:{0x1dcd6f0,0x1dce0d0,0x1dee688,0x1cfef38}){
        start();missing=address;tick(0x40);missing=0;assert(!picker::menu_open());
    }
    show();missing=0x1dce434;tick(0x40,-1,true);missing=0;tick(0x40);
    start();*rules|=8;tick(0x40);assert(!picker::menu_open());
    start();put(pages[0].data()+0x768,0x1dce0e8);put(table,0x1dcdc50);tick(0x40);
    assert(!picker::menu_open());
    for(BYTE* p:{table,controllers,controllers+1,queue,queue+12,task,task+4,task+8,
                 task+16,task+17,task+18,picks+4}){
        start();*p^=1;tick(0x40);assert(!picker::menu_open());
    }
    for(unsigned key:{0x10,0x40,0x1000}){
        show();tick(0x40,0,true);put(count,1);picks[0]=0;
        tick(key);tick();assert(!picker::menu_open());
    }
    show();tick(0x40,0,true);tick(); // Native selection rejected.
    show(1);tick(0x40,0,true);put(count,1);picks[0]=15;tick();
    show();tick(0x40,0,true);put(count,1);picks[0]=0;stock[109]=38;tick(0,-1,false,0,true);
    std::puts("Default Memory menu, manual selection, confirmation, interrupted hands and fallback passed.");
}
