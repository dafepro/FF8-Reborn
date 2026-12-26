#pragma once
// Re-challenge through the field's own card interaction. The game settles
// trades, updates quests and finishes NPC dialogue before the choice opens.
namespace quick_rematch {
static constexpr uint32_t buttons=0x1ce48b0,previous=buttons+4,pressed=buttons+8,locked=0x1ce4775;
static constexpr uint32_t active_list=0x1dcd6f0,board=0x1dcdc50,transition=0x1dcd78e;
static constexpr uint32_t controllers=0x1dcd78c,deck=0x1dcd7ad,result=0x1dcd7b4;
static constexpr uint32_t stride=0x264,request=0x24a,talk_slot=0x172,priority=0x174,script=0x178;
static constexpr uint16_t card=0x80,confirm=0x40,back=0x10,directions=0xf000;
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
enum Phase { idle,invited,playing,returning,asking,releasing,requested };
struct Challenge {
    Phase phase=idle;
    Field field{};
    unsigned npc=0;
    uint16_t script_id=0;
    uint8_t idle_priority=0;
    int32_t position[3]{};
    bool saw_board=false,finish=false,shown=false;
    double expiry=0;
    unsigned ready=0,unseen=0;
};
static Challenge match;
static bool menu_open(){return match.phase==asking;}
static bool capturing(){return menu_open()||match.phase==releasing;}
static void presented(){match.shown=true;match.unseen=0;}
static bool cancel(){
    if(match.phase==requested)qol_notice::show(L"Rematch unavailable");
    match={};
    return false;
}
static bool eligible(){
    uint8_t players[2],opponent;
    return read(controllers,players)&&((players[0]==2&&players[1]==3)||(players[0]==3&&players[1]==2))&&
        read(deck,opponent)&&opponent<=232&&opponent!=1; // Queen of Cards can leave after the trade.
}
static void tick(int mode){
    if(!available()){match={};return;}
    if(match.phase==idle)return;
    if(mode==8){
        if(match.phase==invited&&now()<=match.expiry)match.phase=playing;
        if(match.phase!=playing){cancel();return;}
        // Require a live board in this invitation. The result alone can
        // still hold a previous win while reading or declining the rules.
        uint32_t list;
        if(!match.saw_board&&read(active_list,list)&&list==board&&eligible())match.saw_board=true;
        match.expiry=now()+20;
        return;
    }
    if((mode!=1&&(mode!=0||capturing()||match.phase==requested))||
       (!menu_open()&&now()>match.expiry)){cancel();return;}
    if(mode==1&&match.phase==playing){
        uint8_t outcome,next;
        if(!match.saw_board||!read(result,outcome)||outcome>2||!read(transition,next)||next!=6){
            cancel();return;
        }
        match.phase=returning;
    }
}
static bool same_npc(const Field& f){
    uint16_t id;
    return match.field==f&&match.npc<f.count&&read(f.actor(match.npc)+script,id)&&id==match.script_id;
}
static bool stationary(const Field& f){
    int32_t position[3];
    return read(f.actor(f.player)+0x190,position)&&!std::memcmp(position,match.position,sizeof(position));
}
static bool focused(){
    return retro_panel::attached&&retro_panel::focused(retro_panel::attached);
}

// The mapped field words are refreshed before the entity pass. Consume
// them there, before player movement and the talk/card buttons are read.
// Wait for release so a menu confirmation cannot also talk to the NPC.
static void input(){
    if(!capturing())return;
    Field f;
    uint8_t lock,level,pending;
    uint16_t slot;
    if(!available()||!focused()||!f.load()||!same_npc(f)||!stationary(f)||!read(locked,lock)||lock||
       !read(f.actor(match.npc)+talk_slot,slot)||slot!=0xffff||
       !read(f.actor(match.npc)+priority,level)||level!=match.idle_priority||
       !read(f.actor(match.npc)+request,pending)||pending){cancel();return;}
    auto* keys=static_cast<uint8_t*>(native_pose::writable_guest(buttons,10));
    if(!keys){cancel();return;}
    uint16_t held,edges;
    std::memcpy(&held,keys,2);
    std::memcpy(&edges,keys+(pressed-buttons),2);
    keys[0]=keys[1]=keys[8]=keys[9]=0;
    if(retro_panel::is_open())return;
    if(match.phase==releasing){
        if(!held&&!edges){
            if(match.finish)match={};
            else{match.phase=requested;match.ready=0;match.expiry=now()+2;}
        }
        return;
    }
    // A lost GL context must never trap the player behind a hidden menu.
    if(++match.unseen>12){cancel();return;}
    if(!match.shown)return;
    if(edges&(back|confirm)){
        if(edges&back)match.finish=true;
        match.phase=releasing;
        match.expiry=now()+5;
    }else if(edges&directions)match.finish=!match.finish;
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
    if(capturing())return false;
    uint16_t keys,last;
    uint8_t lock;
    if(!read(buttons,keys)||!read(previous,last)||!read(locked,lock))return cancel();
    // A real card press takes precedence and starts tracking a fresh target.
    if(!lock&&(keys&~last&card)){match={};return f.load();}
    if(match.phase!=returning&&match.phase!=invited&&match.phase!=requested)return false;
    if(!f.load()||!same_npc(f))return cancel();
    const uint32_t actor=f.actor(match.npc);
    uint16_t slot;
    uint8_t level,pending;
    if(!read(actor+talk_slot,slot)||!read(actor+priority,level)||!read(actor+request,pending))return cancel();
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
    if(now()>match.expiry||retro_panel::is_open()||!focused()||!stationary(f))return cancel();
    replay=match.phase==requested;
    return true;
}
static void __cdecl interaction(void* cpu){
    Field f;
    bool replay=false;
    if(!prepare(f,replay)){original(cpu);return;}
    uint8_t* requests[32];
    if(!slots(f,requests)){cancel();original(cpu);return;}
    if(match.phase==returning){
        match.phase=asking;
        original(cpu);return;
    }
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
