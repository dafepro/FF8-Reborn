#pragma once

// EFIGS guest addresses, inside the existing Triple Triad limiter only.
// The trade tasks and ten card sprites fit in one checked, writable page.
// This is temporary presentation state. The game's award pass reads the card
// IDs and owners later, after any outgoing animations have finished.
namespace quick_rewards {
// Remastered's per-frame scheduler and its UI read the active queue here.
// The older self-contained loop uses a different word at 0x1dcd768.
constexpr uint32_t base=0x1dcd6f0;
constexpr uint32_t list=0x1dcd7c0, cards=0x1dcd7d8, pool=0x1dcda18;
constexpr unsigned acknowledged=0x1dcd7bc-base;
constexpr unsigned task_size=0x14, capacity=4, card_size=0x20, hand=5;
constexpr unsigned size=pool+capacity*task_size-base;
static_assert((base&4095)+size<=4096);

static uint32_t word(const BYTE* p){
    uint32_t value;
    memcpy(&value,p,sizeof(value));
    return value;
}

static bool active_trade(const BYTE* state){
    return state&&word(state)==list&&word(state+(list-base))==pool;
}

static bool collect(BYTE* state){
    if(!active_trade(state))return false;
    const auto* queue=state+(list-base);
    // Confirm the active trade list, its layout and the live task chain.
    // A result byte alone can still contain the previous game's win.
    constexpr uint32_t last=pool+(capacity-1)*task_size;
    if(word(queue+4)!=last||word(queue+8)!=pool||
       word(queue+12)!=(task_size|(capacity<<16)))return false;
    const auto* driver=state+(pool-base);
    auto* transfer=state+(last-base);
    // Trade driver, card animation, drawing, transfer. During prize selection
    // the fourth callback is different, even if the same slot is in use.
    constexpr uint32_t handlers[]={0x535320,0x534dd0,0x5352f0,0x535ae0};
    for(unsigned i=0;i<capacity;++i){
        const auto* task=driver+i*task_size;
        const uint32_t next=i+1<capacity?pool+(i+1)*task_size:0;
        if(!(task[0]&1)||word(task+4)!=next||word(task+8)!=handlers[i])return false;
    }
    if(driver[12]!=2||driver[13]!=1||transfer[12]!=1||transfer[13]!=1||word(state+acknowledged)!=0)return false;

    const unsigned player=word(state+(0x1dcd7d0-base));
    const auto* controllers=state+(0x1dcd78c-base);
    if(player>1||controllers[player]!=2||controllers[player^1]!=3||
       state[0x1dcd7b4-base]!=0||transfer[14]!=player)return false;

    // The engine has already resolved One, Diff, Direct or All. The incoming
    // pass scans the opponent's five slots, starting animation 3 only for
    // those now owned by the player. Wait for the first such animation.
    auto* opponent=state+(cards-base)+(player^1)*hand*card_size;
    constexpr BYTE incoming=3, finish=47;
    unsigned prizes=0;
    for(unsigned i=0;i<hand;++i){
        const auto* slot=opponent+i*card_size;
        if(slot[10]>1||slot[0]>=110||!(slot[4]&1))return false;
        if(slot[10]!=player)continue;
        if(!prizes){
            if(transfer[15]!=i+1||slot[8]!=incoming||slot[9]>1)return false;
        }else if(slot[8]!=0)return false;
        ++prizes;
    }
    if(!prizes)return false;

    // Run the normal animation cleanup for every prize on the same tick.
    // Leave the wait-for-completion flag set. The engine advances to the
    // outgoing pass itself, then grants the cards exactly once.
    for(unsigned i=0;i<hand;++i){
        auto* slot=opponent+i*card_size;
        if(slot[10]==player){slot[8]=incoming;slot[9]=finish;}
    }
    transfer[15]=hand;
    // Mark the skipped receipt as seen. Otherwise the game waits for a
    // button on an empty board. This flag is reset at the start of trade.
    state[acknowledged]=1;
    return true;
}
}
