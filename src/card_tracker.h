#pragma once
// Read-only. Inspect prizes only once the live trade driver is showing
// a player's win. Never reveal a hand during the match.
namespace card_tracker {
using card_recipes::Progress;
static int held(const BYTE* stock,int id){
    if(id<77)return stock[id]&127;
    const unsigned bit=id-77;
    return stock[id]==240&&(stock[110+bit/8]&(1u<<(bit%8)))?1:0;
}
static Progress inspect(const BYTE* state,const BYTE* stock,int target,int& incoming){
    using namespace quick_rewards;
    using quick_rewards::base;
    if(!card_recipes::valid(target)||word(state)!=list||word(state+(list-base))!=pool||
       state[0x1dcd7b4-base]!=0)return {};
    const auto* driver=state+(pool-base);
    if(!(driver[0]&1)||word(driver+8)!=0x535320||driver[12]>2)return {};
    const unsigned side=word(state+(0x1dcd7d0-base));
    const auto* controllers=state+(0x1dcd78c-base);
    if(side>1||controllers[side]!=2||controllers[side^1]!=3)return {};
    const auto* own=state+(cards-base)+side*hand*card_size;
    const auto* prizes=state+(cards-base)+(side^1)*hand*card_size;
    Progress p{target,held(stock,target),0};
    bool won=false;
    for(unsigned i=0;i<hand;++i){
        const auto* slot=prizes+i*card_size;
        if(!(slot[4]&1)||slot[0]>=110||own[i*card_size]>=110)return {};
        // The game temporarily subtracts all five stakes during selection.
        if(own[i*card_size]==target)++p.owned;
        if(slot[0]==target){
            p.slots|=1u<<i;
            won|=slot[10]==side;
        }
    }
    if(driver[12]==2){
        if(won)incoming=target;
        return {};
    }
    return p.owned>(target<77?100:1)?Progress{}:p;
}
static void tick(int mode){
    static int incoming=-1;
    qol_notice::progress={};
    const int target=display_settings.card_target;
    if(!enabled||!display_settings.engine_ready||!card_recipes::valid(target)){incoming=-1;return;}
    if(incoming!=target)incoming=-1;
    BYTE stock[115];
    if(mode==8){
        BYTE state[quick_rewards::size];
        if(native_pose::fetch(quick_rewards::base,state,sizeof(state))&&
           native_pose::fetch(last_hand::inventory,stock,sizeof(stock)))
            qol_notice::progress=inspect(state,stock,target,incoming);
    }else if(mode!=0&&incoming>=0){
        // Read the actual inventory on return, after any Direct losses and
        // inventory limits have been applied by the game.
        if(mode==1&&native_pose::fetch(last_hand::inventory,stock,sizeof(stock)))
            qol_notice::show(qol_notice::count({target,held(stock,target),0}));
        incoming=-1;
    }
}
}
