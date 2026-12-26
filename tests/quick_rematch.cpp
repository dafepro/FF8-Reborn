#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <initializer_list>

#ifndef _WIN32
#define __cdecl
#endif

// Synthetic EFIGS field, actor table and card state. Only the interaction
// selector is substituted. Exercise the same hook and presentation ticks
// used in the game, without requiring a window or any game data.
static void check(bool ok,const char* reason){
    if(!ok){std::fprintf(stderr,"Quick rematch failed: %s\n",reason);std::exit(1);}
}
constexpr uint32_t others=0x1d9cf88,player_index=0x1cd8fd0,other_count=0x1d9d019;
static struct Layout {uint32_t field=0x1cd2fc0;} layout,*engine_layout=&layout;
static struct Settings {bool engine_ready=true,quick_rematch=true;} display_settings;
static bool enabled=true;
static double time_s=0;
static double now(){return time_s;}
namespace retro_panel {
static bool visible=true,menu=false,attached=true;
static bool focused(bool){return visible;}
static bool is_open(){return menu;}
}
namespace qol_notice {
static const wchar_t* message;
static void show(const wchar_t* text){message=text;}
}
namespace native_pose {
constexpr uint32_t start=0x1cd0000;
static uint8_t data[0x100000];
static uint32_t missing;
static void* writable_guest(uint32_t addr,size_t n){
    if(addr<start||addr-start>sizeof(data)-n||addr==missing)return nullptr;
    return data+(addr-start);
}
static bool fetch(uint32_t addr,void* into,size_t n){
    auto* from=writable_guest(addr,n);
    if(!from)return false;
    std::memcpy(into,from,n);return true;
}
}
struct Site {uint32_t call,target;void(__cdecl *hook)(void*);void(__cdecl **original)(void*);};
#include "../src/quick_rematch.h"
namespace qr=quick_rematch;

constexpr uint32_t list=0x1d00000,keys=0x1ce48b0,old=keys+4,lock=0x1ce4775,hand=0x1dcd78c;
static uint32_t npc=1,player=0,count=3;
static uint32_t actor(unsigned index){return list+index*0x264;}
static uint8_t& byte(uint32_t address){return native_pose::data[address-native_pose::start];}
static uint8_t& request(unsigned index){return byte(actor(index)+0x24a);}
static void write(uint32_t address,uint32_t value,unsigned n=2){std::memcpy(&byte(address),&value,n);}
static int target,calls,attempts;
static void __cdecl select_actor(void* cpu){
    check(cpu==&calls,"CPU not forwarded");
    ++calls;
    if(byte(lock))return;
    const unsigned pressed=byte(keys)&~byte(old);
    if(pressed&0x80)++attempts;
    if(target>=0&&(pressed&0xc0))request(target)=pressed&0x40?1:2;
}
static bool render;
static void field(int passes=1){
    for(int i=0;i<passes;++i){
        const int before=calls;
        qr::input();
        const auto original_keys=byte(keys);
        qr::site.hook(&calls);
        check(calls==before+1,"selector must run exactly once");
        check(byte(keys)==original_keys,"synthetic input left modified");
        time_s+=1./60;
        qr::tick(1);
        if(render&&qr::menu_open()&&!retro_panel::menu)qr::presented();
    }
}
static void setup(){
    *qr::site.original=select_actor;
    qr::match={};enabled=true;display_settings={};
    native_pose::missing=0;
    retro_panel::visible=retro_panel::attached=render=true;retro_panel::menu=false;
    time_s=0;attempts=calls=0;target=npc;
    std::memset(native_pose::data,0,sizeof(native_pose::data));
    write(layout.field,98);
    write(others,list,4);write(player_index,player);byte(other_count)=uint8_t(count);
    write(actor(npc)+0x172,0xffff);write(actor(npc)+0x178,65);
    byte(keys)=0x80;
    field();
    check(request(npc)==2&&attempts==1,"manual challenge blocked");
    byte(keys)=request(npc)=0;
    write(actor(npc)+0x172,0x135);byte(actor(npc)+0x174)=7;byte(lock)=1;
    field(4);
    write(hand,0x0203);byte(0x1dcd7ad)=221;
    qr::tick(0);
}
static void play(){
    write(0x1dcd6f0,0x1dcdc50,4);
    qr::tick(8);
}
static void leave(unsigned result=0,unsigned transition=6){
    byte(0x1dcd7b4)=uint8_t(result);byte(0x1dcd78e)=uint8_t(transition);
    qr::tick(0);qr::tick(1);
}
static void resume(){
    write(actor(npc)+0x172,0xffff);byte(actor(npc)+0x174)=byte(lock)=0;
}
static void press(uint16_t held,bool fresh=true){
    write(keys,held);write(keys+8,fresh?held:0);
    field();
    check(!byte(keys)&&!byte(keys+1)&&!byte(keys+8)&&!byte(keys+9),"menu input leaked");
    check(!request(npc),"input went to actor");
}
static void menu(){
    setup();play();leave();resume();field(4);
    check(qr::menu_open()&&!qr::match.finish,"menu missing or wrong default");
}
static void accepted(unsigned result){
    setup();if(result==1)write(hand,0x0302);
    play();time_s+=300;qr::tick(8);
    leave(result);field(5);
    byte(lock)=0;field(5);
    check(!request(npc)&&!qr::menu_open()&&attempts==1,"interrupted active script");
    resume();byte(lock)=1;field(5);
    check(!request(npc)&&!qr::menu_open()&&attempts==1,"ignored control lock");
    byte(lock)=0;byte(old)=0x40;field(5);
    byte(old)=0;field(3);
    check(!request(npc)&&!qr::menu_open()&&attempts==1,"insufficient idle passes");
    auto* expected=new uint8_t[sizeof(native_pose::data)];
    std::memcpy(expected,native_pose::data,sizeof(native_pose::data));
    expected[actor(npc)+0x24a-native_pose::start]=2;
    field();
    check(qr::menu_open()&&!qr::match.finish,"rematch not highlighted");
    time_s+=45;field(3);
    press(0x40);press(0x40,false);press(0x40,false);
    check(!qr::menu_open()&&attempts==1,"must release confirm");
    field(4);
    check(attempts==2&&!std::memcmp(expected,native_pose::data,sizeof(native_pose::data)),
          "wrong target or unrelated field/card data changed");
    delete[] expected;
    field(4);
    check(attempts==2&&!qr::menu_open(),"repeated automatically");
}
template<class Change> static void rejected(Change change){
    setup();play();leave();resume();change();
    field(10);check(attempts==1&&!request(npc)&&!qr::menu_open(),"unsafe re-challenge");
}
int main(){
    for(unsigned result=0;result<=2;++result)accepted(result);
    count=32;npc=31;player=18;accepted(0);
    npc=0;accepted(0);
    count=3;npc=1;player=0;
    for(uint16_t arrow:{0x1000,0x2000,0x4000,0x8000}){
        menu();press(arrow);press(arrow,false);
        check(qr::match.finish,"direction must move once");
        press(0x40);field(8);
        check(!qr::capturing()&&attempts==1&&!request(npc),"Finish ignored");
    }
    menu();press(0x10);field(8);
    check(attempts==1&&!qr::capturing(),"Cancel ignored");
    menu();press(0x80);press(0x20);press(0x4000);press(0x1000);
    check(!qr::match.finish&&attempts==1,"menu let extra buttons through");
    retro_panel::menu=true;press(0x40);retro_panel::menu=false;
    check(qr::menu_open(),"hidden choice accepted");
    menu();render=false;field(2);press(0x40);field(8);
    check(attempts==2,"missed rendered frame dropped selection");
    setup();play();leave();resume();render=false;field(4);press(0x40);field(14);
    check(attempts==1&&!qr::capturing(),"invisible menu took input or stalled");
    setup();play();leave(3);resume();field(8);
    check(!qr::menu_open(),"abandoned rules screen");
    setup();play();leave(2,2);resume();field(8);
    check(!qr::menu_open(),"continuing card game");
    setup();write(0x1dcd768,0x1dcdc50,4);qr::tick(8);leave();resume();field(8);
    check(!qr::menu_open(),"stale result without live board");
    for(unsigned opponent:{1u,240u,255u}){
        setup();byte(0x1dcd7ad)=uint8_t(opponent);play();leave();resume();field(8);
        check(!qr::menu_open(),"Queen or invalid opponent");
    }
    for(unsigned controllers:{0x0202u,0x0303u,0u}){
        setup();write(hand,controllers);play();leave();resume();field(8);
        check(!qr::menu_open(),"invalid players");
    }
    setup();resume();field();play();leave();field(8);
    check(!qr::menu_open(),"stale invitation");
    menu();target=2;press(0x40);field(8);
    check(attempts==2&&!request(1)&&!request(2),"challenged different actor");
    menu();target=-1;press(0x40);field(8);
    check(attempts==2&&!request(1),"out of range");
    menu();byte(lock)=1;field();check(!qr::capturing(),"locked actor while menu open");
    menu();write(actor(player)+0x190,200);field();check(!qr::capturing(),"moved while menu open");
    menu();retro_panel::visible=false;field();check(!qr::capturing(),"lost focus");
    menu();qr::tick(0);check(!qr::capturing(),"changed scene");
    menu();press(0x40);write(actor(npc)+0x178,66);field(8);check(attempts==1,"NPC changed after confirm");
    rejected([]{enabled=false;});
    rejected([]{display_settings.quick_rematch=false;});
    rejected([]{display_settings.engine_ready=false;});
    rejected([]{retro_panel::menu=true;});
    rejected([]{retro_panel::visible=false;});
    rejected([]{retro_panel::attached=false;});
    rejected([]{time_s+=21;});
    rejected([]{qr::tick(3);});
    rejected([]{qr::tick(8);});
    rejected([]{write(layout.field,99);});
    rejected([]{write(player_index,2);});
    rejected([]{write(actor(player)+0x190,200);});
    rejected([]{write(others,0xffffff00,4);});
    rejected([]{byte(other_count)=33;});
    rejected([]{write(actor(npc)+0x178,66);});
    rejected([]{native_pose::missing=keys;});
    rejected([]{native_pose::missing=actor(2)+0x24a;});
    rejected([]{request(2)=1;});
    check(request(2)==1,"existing request clobbered");
    std::puts("Rematch menu, results, delayed dialogue, Finish, Cancel and actor changes passed.");
}
