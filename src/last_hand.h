#pragma once

// EFIGS PlayerChooseHandTask. The scheduler at this site handles one side
// at a time. The player still gets the normal confirmation and can edit.
namespace last_hand {
using Hand=std::array<BYTE,5>;
constexpr uint32_t table=0x1dcd768, setup=0x1dce0e8, picker=0x1dce0d0;
constexpr uint32_t queue=0x1dce2b0, count=0x1dce2cc, cursor=0x1dce434;
constexpr uint32_t inventory=0x1cfef38, buttons=0x1dee688;
static void (__cdecl *choose_original)(void*);

struct Memory {
    Hand hand{};
    bool saved=false,pending=false;
    unsigned next=0;
};
static Memory memory;

// Requests expire at the next game tick, including on Random deals.
static void request(bool pressed){memory.pending=pressed;}

static uint32_t word(const BYTE* p){
    uint32_t value;
    memcpy(&value,p,sizeof(value));
    return value;
}

// Picks already made have been debited by the game's own selection code.
// Count only the remaining copies and check the rare-card ownership bits.
static bool available(const Hand& hand,unsigned start,const BYTE* stock){
    BYTE needed[110]{};
    for(unsigned i=start;i<hand.size();++i){
        const unsigned id=hand[i];
        if(id>=110)return false;
        const unsigned copies=++needed[id];
        if(id<77){
            const unsigned held=stock[id]&127;
            if(!(stock[id]&128)||held>100||held<copies)return false;
        }else{
            const unsigned rare=id-77;
            if(copies>1||stock[id]!=240||!(stock[110+rare/8]&(1u<<(rare%8))))return false;
        }
    }
    return true;
}

static bool choosing(const BYTE* game,const BYTE* task){
    const unsigned side=task[18];
    const auto* list=task+(queue-picker);
    // Random and nonstandard controller modes never use this shortcut.
    // Sudden Death redeals bypass the manual selection task entirely.
    return word(game)==setup&&!(word(game+0x2c)&0xe0000008u)&&
        side<2&&game[0x24+side]==2&&game[0x24+(side^1)]==3&&
        word(list)==picker&&word(list+4)==picker&&word(list+8)==picker&&word(list+12)==0x10014&&
        (task[0]&1)&&word(task+4)==0&&word(task+8)==0x537380;
}

static bool pick(void* cpu,const BYTE* picks,unsigned selected,unsigned next){
    if(!memory.saved){qol_notice::show(L"Choose a hand first.");return false;}
    if(!next&&selected){qol_notice::show(L"Clear your picks first.");return false;}
    // Stop on manual input, a cancelled pick or a changed selection.
    if(next>=5||selected!=next||!std::equal(picks,picks+next,memory.hand.begin())||
       !std::all_of(picks+next,picks+5,[](BYTE id){return id==255;}))return false;
    BYTE stock[115];
    auto* focus=static_cast<BYTE*>(native_pose::writable_guest(cursor,4));
    auto* input=static_cast<BYTE*>(native_pose::writable_guest(buttons,10));
    if(!focus||!input||input[0]||input[1]||input[8]||input[9]||
       !native_pose::fetch(inventory,stock,sizeof(stock)))return false;
    if(!available(memory.hand,next,stock)){
        qol_notice::show(L"Some cards are missing.");
        return false;
    }
    // Give the stock picker one confirm on the requested card for this
    // call only. The game owns all inventory and UI updates.
    const uint32_t before=word(focus),id=memory.hand[next];
    memcpy(focus,&id,4);
    input[0]=0x40;
    choose_original(cpu);
    if(native_pose::writable_guest(buttons,10)==input&&input[0]==0x40)input[0]=0;
    if(native_pose::writable_guest(cursor,4)==focus&&word(focus)==id)memcpy(focus,&before,4);
    if(next<4)memory.next=next+1;
    return true;
}

static void __cdecl choose(void* cpu){
    const bool pressed=memory.pending;
    const unsigned next=memory.next;
    memory.pending=false;
    memory.next=0;
    BYTE game[0x30],task[count-picker+4];
    if(!enabled||!display_settings.engine_ready||!display_settings.reuse_hand||game_mode()!=8||
       !native_pose::fetch(table,game,sizeof(game))||!native_pose::fetch(picker,task,sizeof(task))||
       !choosing(game,task)){
        choose_original(cpu);return;
    }
    const unsigned selected=word(task+(count-picker));
    const auto* picks=game+4+task[18]*5;
    if(task[16]==3&&selected==5){
        // Stage 2 is a question. Stage 3 means the player accepted the hand.
        if(std::all_of(picks,picks+5,[](BYTE id){return id<110;})){
            std::copy_n(picks,5,memory.hand.begin());
            memory.saved=true;
        }
    }else if((pressed||next)&&task[16]==1&&task[17]==1&&!retro_panel::is_open()&&
             pick(cpu,picks,selected,next))return;
    choose_original(cpu);
}
constexpr Site site={0x898b36,0x8a08b0,choose,&choose_original};
}
