#pragma once

// EFIGS PlayerChooseHandTask. The scheduler at this site handles one side
// at a time. The player still gets the normal confirmation and can edit.
namespace last_hand {
using Hand=std::array<BYTE,5>;
constexpr uint32_t table=0x1dcd6f0, setup=0x1dce0e8, picker=0x1dce0d0;
constexpr uint32_t hands=0x1dcd76c, controllers=0x1dcd78c, rules=0x1dcd794;
constexpr uint32_t queue=0x1dce2b0, count=0x1dce2cc, cursor=0x1dce434;
constexpr uint32_t inventory=0x1cfef38, buttons=0x1dee688;
static void (__cdecl *choose_original)(void*);

enum class Phase { ready, menu, filling, manual };
struct Memory {
    Hand hand{};
    bool saved=false;
    Phase phase=Phase::ready;
    bool manual=false,shown=false;
    unsigned next=0,unseen=0;
};
static Memory memory;

static bool menu_open(){return memory.phase==Phase::menu;}
static void presented(){memory.shown=true;memory.unseen=0;}
static void reset_picker(){
    memory.phase=Phase::ready;
    memory.manual=memory.shown=false;
    memory.next=memory.unseen=0;
}
static void tick(int mode){
    if(mode!=8||!enabled||!display_settings.engine_ready||!display_settings.reuse_hand)reset_picker();
    // Called before drawing each swap. Only a successful blit can arm the
    // next input, even if the old tile survived a resize or menu overlay.
    else memory.shown=false;
}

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
    // Random and nonstandard controller modes never show this menu.
    // Sudden Death redeals bypass the manual selection task entirely.
    const auto* players=game+(controllers-table);
    return word(game)==setup&&!(word(game+(rules-table))&0xe0000008u)&&
        side<2&&players[side]==2&&players[side^1]==3&&
        word(list)==picker&&word(list+4)==picker&&word(list+8)==picker&&word(list+12)==0x10014&&
        (task[0]&1)&&word(task+4)==0&&word(task+8)==0x537380;
}

// These are the game's mapped inputs, shared by keyboard and controller.
// The card loop rebuilds the press and repeat words after moving its cursor.
// Consume both for this tick, leaving the held state and other inputs alone.
static constexpr unsigned confirm=0xc0,cancel=0x10,directions=0xf000;
static void consume(BYTE* input){
    input[0]=input[1]=input[8]=input[9]=0;
}
static void prompt(BYTE* input){
    const unsigned pressed=input[0]|(unsigned(input[1])<<8);
    if(retro_panel::is_open()){
        memory.shown=false;
        consume(input);return;
    }
    // Multiple logic ticks can run between swaps. Give transient draw
    // failures time to recover, but never trap input behind a lost overlay.
    if(++memory.unseen>8){
        memory.phase=Phase::manual;
        memory.shown=false;
        return;
    }
    consume(input);
    if(!memory.shown)return;
    if(pressed&cancel)memory.phase=Phase::manual;
    else if(pressed&confirm)memory.phase=memory.manual?Phase::manual:Phase::filling;
    else if(pressed&directions){
        memory.manual=!memory.manual;
        memory.shown=false; // Wait for the new cursor position before accepting.
    }
}

static bool pick(void* cpu,const BYTE* picks,unsigned selected,BYTE* input){
    const unsigned next=memory.next;
    // Stop on manual input, a cancelled pick or a changed selection.
    if(next>=5||selected!=next||!std::equal(picks,picks+next,memory.hand.begin())||
       !std::all_of(picks+next,picks+5,[](BYTE id){return id==255;}))return false;
    BYTE stock[115];
    auto* focus=static_cast<BYTE*>(native_pose::writable_guest(cursor,4));
    // Holding the button used to confirm Memory can generate a repeat.
    if(!focus||input[0]||input[1]||(input[8]&~confirm)||input[9]||
       !native_pose::fetch(inventory,stock,sizeof(stock)))return false;
    if(!available(memory.hand,next,stock)){
        qol_notice::show(L"Some cards are missing.");
        return false;
    }
    // Give the stock picker one confirm on the requested card for this
    // call only. The game owns all inventory and UI updates.
    const uint32_t before=word(focus),id=memory.hand[next];
    memcpy(focus,&id,4);
    consume(input);
    input[0]=0x40;
    choose_original(cpu);
    if(native_pose::writable_guest(buttons,10)==input&&input[0]==0x40)input[0]=0;
    if(native_pose::writable_guest(cursor,4)==focus&&word(focus)==id)memcpy(focus,&before,4);
    if(++memory.next==5)memory.phase=Phase::manual;
    return true;
}

static void __cdecl choose(void* cpu){
    BYTE game[rules-table+4],task[count-picker+4];
    if(!enabled||!display_settings.engine_ready||!display_settings.reuse_hand||game_mode()!=8||
       !native_pose::fetch(table,game,sizeof(game))||!native_pose::fetch(picker,task,sizeof(task))||
       !choosing(game,task)){
        reset_picker();choose_original(cpu);return;
    }
    const unsigned selected=word(task+(count-picker));
    const auto* picks=game+(hands-table)+task[18]*5;
    if(task[16]==0)reset_picker();
    else if(task[16]==3&&selected==5){
        // Stage 2 is a question. Stage 3 means the player accepted the hand.
        if(std::all_of(picks,picks+5,[](BYTE id){return id<110;})){
            std::copy_n(picks,5,memory.hand.begin());
            memory.saved=true;
        }
        reset_picker();
    }else if(task[16]==1&&task[17]==1){
        if(memory.phase==Phase::ready){
            memory.phase=Phase::manual;
            BYTE stock[115];
            if(memory.saved&&!selected&&std::all_of(picks,picks+5,[](BYTE id){return id==255;})&&
               native_pose::fetch(inventory,stock,sizeof(stock))){
                if(available(memory.hand,0,stock))memory.phase=Phase::menu;
                else qol_notice::show(L"Some cards are missing.");
            }
        }
        if(menu_open()||memory.phase==Phase::filling){
            auto* input=static_cast<BYTE*>(native_pose::writable_guest(buttons,10));
            if(!input||(menu_open()&&selected))memory.phase=Phase::manual;
            else{
                if(menu_open())prompt(input);
                if(memory.phase==Phase::filling){
                    if(!retro_panel::is_open()&&pick(cpu,picks,selected,input))return;
                    memory.phase=Phase::manual;
                }
            }
        }
    }else if(task[16]==2||menu_open()||memory.phase==Phase::filling){
        // Declining the normal final confirmation returns to manual edits.
        memory.phase=Phase::manual;
    }
    choose_original(cpu);
}
constexpr Site site={0x898b36,0x8a08b0,choose,&choose_original};
}
