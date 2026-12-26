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
static BYTE *table=pages[0].data()+0x768,*task=pages[1].data()+0xd0,*queue=pages[1].data()+0x2b0,
            *count=pages[1].data()+0x2cc,*buttons=pages[2].data()+0x688,*stock=pages[3].data()+0xf38;
static BYTE* picks;
static void prepare(unsigned side){
    pages={};
    put(table,0x1dce0e8);put(table+0x2c,0x87);
    table[0x24+side]=2;table[0x24+(side^1)]=3;
    std::fill_n(table+4,10,255);
    picks=table+4+side*5;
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
static void tick(bool pressed,int card=-1,bool warning=false){
    const Pages before=pages;
    Pages expected=pages;
    if(card>=0){
        put(expected[1].data()+0x434,card);
        expected[2][0x688]=0x40;
    }
    unsigned calls=0;
    qol_notice::messages=0;
    last_hand::request(pressed);
    last_hand::site.hook(&calls);
    assert(calls==1&&observed==expected&&pages==before);
    assert(qol_notice::messages==unsigned(warning));
}
static void reuse(unsigned side){
    last_hand::memory={};
    prepare(side^1);
    tick(true,-1,true);
    std::copy(hand.begin(),hand.end(),picks);
    put(count,5);
    task[16]=2;tick(false);assert(!last_hand::memory.saved);
    task[16]=3;tick(false);assert(last_hand::memory.saved&&last_hand::memory.hand==hand);
    prepare(side);
    for(unsigned i=0;i<5;++i){
        tick(i==0,hand[i]);
        picks[i]=hand[i];put(count,i+1);
        if(hand[i]<77)--stock[hand[i]];else stock[hand[i]]=38;
    }
    task[16]=2;tick(false);tick(true); // Always leave the confirmation to the player.
}
int main(){
    *last_hand::site.original=original;
    reuse(0);reuse(1);
    prepare(1);
    for(unsigned id:{0,76,77,109,110,114}){
        --stock[id];tick(true,-1,true);++stock[id];
    }
    assert(!last_hand::available({77,77,0,0,76},0,stock));
    assert(!last_hand::available({0,76,77,109,110},0,stock));
    last_hand::request(true);tick(false); // Previous tick's key press has expired.
    mode=1;tick(true);mode=8;
    for(bool* flag:{&enabled,&display_settings.engine_ready,&display_settings.reuse_hand}){
        *flag=false;tick(true);*flag=true;
    }
    retro_panel::open=true;tick(true);retro_panel::open=false;
    for(unsigned address:{0x1dcd768,0x1dce0d0,0x1dce434,0x1dee688,0x1cfef38}){
        missing=address;tick(true);missing=0;
    }
    // Reject Random, non-manual tasks (including redeals), inactive
    // stages, mismatched controllers and a stale selection.
    table[0x2c]|=8;tick(true);table[0x2c]&=~8;
    for(BYTE* p:{table,table+0x24,table+0x25,queue,queue+12,task,task+4,task+8,
                 task+16,task+17,task+18,picks+4}){
        *p^=1;tick(true);*p^=1;
    }
    for(unsigned i:{0,1,8,9}){
        prepare(0);tick(true,0);
        put(count,1);picks[0]=0;
        buttons[i]=1;tick(false);buttons[i]=0;
        tick(false);tick(true,-1,true); // Manual input stopped the sequence.
    }
    prepare(0);tick(true,0);tick(false); // First card rejected by the game.
    prepare(1);tick(true,0);put(count,1);picks[0]=15;tick(false);
    prepare(0);tick(true,0);put(count,1);picks[0]=0;stock[109]=38;tick(false,-1,true);
    std::puts("Triple Triad last hand passed.");
}
