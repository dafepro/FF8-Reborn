#pragma once
// Included by engine_rate.h for the EFIGS field loop. Re-challenge through
// the field's card button. A jump back into Triple Triad would skip the
// scripts that own rule changes, quest progress and the next invitation.
namespace quick_rematch {
static constexpr uint32_t buttons=0x1ce48b0,previous=buttons+4,locked=0x1ce4775;
static constexpr uint32_t controllers=0x1dcd78c,deck=0x1dcd7ad,result=0x1dcd7b4;
static constexpr uint32_t stride=0x264,request=0x24a,talk_slot=0x172,priority=0x174,script=0x178;
static constexpr uint8_t card=0x80,confirm=0x40;
static void (__cdecl *original)(void*);

template<class T> static bool read(uint32_t address,T& value){
    return native_pose::fetch(address,&value,sizeof(value));
}
static bool available(){return enabled&&display_settings.engine_ready&&display_settings.quick_rematch;}
struct Field {
    uint32_t list;
    uint16_t id,player;
    uint8_t count;
    uint32_t actor(unsigned i)const{return list+i*stride;}
    bool load(){
        return read(engine_layout->field,id)&&read(others,list)&&list&&read(other_count,count)&&
            count>1&&count<=32&&list<=UINT32_MAX-count*stride&&read(player_index,player)&&player<count;
    }
    bool operator==(const Field& f)const{
        return list==f.list&&count==f.count&&id==f.id&&player==f.player;
    }
};
enum Phase { idle,invited,playing,returning };
struct Challenge {
    Phase phase=idle;
    Field field{};
    unsigned npc=0;
    uint16_t script_id=0;
    uint8_t idle_priority=0;
    int32_t position[3]{};
    bool queued=false;
    double expiry=0;
    unsigned ready=0;
};
static Challenge match;
static bool cancel(){
    if(match.queued)qol_notice::show(L"Rematch unavailable");
    match={};
    return false;
}
static bool eligible(){
    uint8_t players[2],opponent;
    return read(controllers,players)&&((players[0]==2&&players[1]==3)||(players[0]==3&&players[1]==2))&&
        read(deck,opponent)&&opponent<=232&&opponent!=1; // Queen of Cards can leave after the trade.
}
// The key is edge-triggered by the menu input handler. Do not retain a
// request across a reset, scene change or an abandoned rules screen.
static void tick(int mode,bool pressed){
    if(!available()){match={};return;}
    if(mode==8){
        if(match.phase==invited&&now()<=match.expiry)match.phase=playing;
        if(match.phase!=playing||!eligible()){
            if(pressed)qol_notice::show(L"Rematch unavailable");
            if(match.phase!=playing)match={};
            match.queued=false;
            return;
        }
        if(pressed){
            match.queued=!match.queued;
            qol_notice::show(match.queued?L"Rematch queued":L"Rematch cancelled");
        }
        match.expiry=now()+20;
        return;
    }
    if(match.phase==idle)return;
    if((mode!=1&&mode!=0)||now()>match.expiry){cancel();return;}
    if(mode==1&&match.phase==playing){
        uint8_t outcome;
        if(!match.queued||!read(result,outcome)||outcome>2){cancel();return;}
        match.phase=returning;
    }
}
// Only the field interaction routine chooses an actor. It writes one
// request byte (2 for cards), consumed by the NEXT field script pass.
// Check every slot before the call so an existing request is never changed.
static bool slots(const Field& f,uint8_t** addresses){
    for(unsigned i=0;i<f.count;++i){
        addresses[i]=static_cast<uint8_t*>(native_pose::writable_guest(f.actor(i)+request,1));
        if(!addresses[i]||*addresses[i])return false;
    }
    return true;
}
static bool prepare(Field& f,bool& replay){
    if(!available()){match={};return false;}
    uint8_t keys,last,lock;
    if(!read(buttons,keys)||!read(previous,last)||!read(locked,lock))return cancel();
    // A real card press takes precedence and starts tracking a fresh target.
    if(!lock&&(keys&~last&card)){match={};return f.load();}
    if(match.phase!=returning&&match.phase!=invited)return false;
    if(!f.load()||!(match.field==f))return cancel();
    const uint32_t actor=f.actor(match.npc);
    uint16_t id,slot;
    uint8_t level,pending;
    if(!read(actor+script,id)||id!=match.script_id||!read(actor+talk_slot,slot)||
       !read(actor+priority,level)||!read(actor+request,pending))return cancel();
    // Drop a declined invitation once its talk script has returned.
    if(match.phase==invited){
        if(!pending&&slot==0xffff&&level<7)cancel();
        return false;
    }
    // Wait for control, priority 7 (talk) to finish and all buttons
    // to be released. Require several clear passes even at 60 FPS.
    if(lock||slot!=0xffff||level!=match.idle_priority){match.ready=0;return false;}
    if(pending||(keys&~last&confirm))return cancel();
    if(keys||last){match.ready=0;return false;}
    if(++match.ready<4)return false;
    int32_t position[3];
    if(now()>match.expiry||retro_panel::is_open()||!retro_panel::attached||
       !retro_panel::focused(retro_panel::attached)||!read(f.actor(f.player)+0x190,position)||
       std::memcmp(position,match.position,sizeof(position)))return cancel();
    replay=true;
    return true;
}
static void __cdecl interaction(void* cpu){
    Field f;
    bool replay=false;
    if(!prepare(f,replay)){original(cpu);return;}
    uint8_t* requests[32];
    if(!slots(f,requests)){cancel();original(cpu);return;}
    uint8_t* input=nullptr;
    if(replay){
        input=static_cast<uint8_t*>(native_pose::writable_guest(buttons,1));
        if(!input||*input){cancel();original(cpu);return;}
        *input=card;
    }
    original(cpu);
    if(input)*input=0;

    for(unsigned i=0;i<f.count;++i)if(*requests[i]==2){
        if(replay&&i!=match.npc){
            // Someone else moved in front. Withdraw only our synthetic
            // request, before the guest can start that person's script.
            *requests[i]=0;
            cancel();return;
        }
        match={};
        const uint32_t actor=f.actor(i);
        if(i!=f.player&&read(actor+script,match.script_id)&&read(actor+priority,match.idle_priority)&&
           match.idle_priority<7&&read(f.actor(f.player)+0x190,match.position)){
            match.field=f;match.npc=i;match.phase=invited;match.expiry=now()+60;
        }
        return;
    }
    cancel();
}
static constexpr Site site{0x28a4d1,0x293ea0,interaction,&original};
}
