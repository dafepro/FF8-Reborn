#pragma once
// Included inside engine_rate. Smooth the change between two locomotion
// clips after the usual half-tick interpolation, only for the field player.
namespace hd_locomotion {
static unsigned transitions=0,samples=0;
static constexpr unsigned duration=6; // 100 ms, independent of clip speed
struct Sample : ActorClip {
    int32_t xyz[3];
    uint32_t tick;
    uint16_t cursor,bones;
    bool direction;
    unsigned size()const{return 4+4*bones;}
    uint32_t address()const{return data+(cursor>>4)*size();}
    bool read(){
        using quick_rematch::read;
        uint32_t list=0;
        uint16_t player,id,keys;
        uint8_t lock;
        if(!read(quick_rematch::locked,lock)||lock||!read(player_index,player)||player>=entity_count(list)||
           !read(engine_layout->field,id)||!read_actor(list+player*quick_rematch::stride,id)||
           !read(field_frames,tick)||!read(quick_rematch::buttons,keys)||!read(actor+0x190,xyz))return false;
        // Some unlocked scripts animate the player while a message is up.
        // The same EFIGS active-window mask is used by field_dialogue.
        uint32_t dialogue=0;uint8_t windows=0;
        if(read(field_dialogue::state_ptr,dialogue)&&dialogue&&dialogue<=UINT32_MAX-0xd4&&
           read(dialogue+0xd3,windows)&&windows)return false;
        direction=(keys&quick_rematch::directions)!=0;
        BYTE header[0x80];int32_t tag;
        if(!read(model,header)||(header[0x60]&1)||(header[0x72]&4))return false;
        memcpy(&tag,header,4);if(tag==-1)return false;
        memcpy(&data,header+8,4);memcpy(&length,header+12,2);memcpy(&bones,header+14,2);
        memcpy(&cursor,header+0x52,2);
        return data&&bones>=2&&bones<=max_bones&&length>=16&&cursor<length&&
               uint64_t(data)+((length+15u)>>4)*size()<=0x100000000ULL;
    }
    // The native builder processes the whole table in one call. Editing any
    // part of a shared clip would also change an NPC's pose on this tick.
    bool exclusive()const{
        uint32_t table[32];
        if(!quick_rematch::read(models,table)||table[slot]!=model)return false;
        const uint64_t stop=uint64_t(data)+((length+15u)>>4)*size();
        for(unsigned i=0;i<std::size(table);++i){
            if(i==slot||!table[i])continue;
            struct {int32_t active;uint32_t unused,data;uint16_t length,bones;} clip;
            if(!quick_rematch::read(table[i],clip))return false;
            if(clip.active==-1||!clip.data||!clip.length)continue;
            const auto end=uint64_t(clip.data)+((clip.length+15u)>>4)*(4+4*clip.bones);
            if(clip.data<stop&&data<end)return false;
        }
        return true;
    }
};
struct History {
    Sample prior;
    bool moved,edge,pending_steer;
    unsigned age;
    BYTE displayed[keyframe_bytes];
    int16_t offset[max_bones-1][3];
};
static History history{};
static void reset(){history.prior.model=0;}

// An integral pose (including single-frame idle) needs its own backup.
// Fractional poses already have one containing the unmodified keyframe.
static bool apply(const Sample& s,const BYTE* target,PosePatches& patches){
    if(!s.exclusive())return false;
    const uint32_t at=s.address();
    const unsigned size=s.size(),first=std::min(size,4096u-(at&4095));
    if(!native_pose::writable_guest(at,first)||
       (first<size&&!native_pose::writable_guest(at+first,size-first)))return false;
    bool saved=false;
    for(unsigned i=0;i<patches.count;++i){
        const auto& p=patches.entries[i];
        if(p.address==at&&p.size==size)saved=true;
        else if(p.address<uint64_t(at)+size&&at<uint64_t(p.address)+p.size)return false;
    }
    if(!saved){
        if(patches.count>=std::size(patches.entries))return false;
        auto& p=patches.entries[patches.count++];
        p.address=at;p.size=size;memcpy(p.bytes,target,size);
    }
    return store(at+8,history.displayed+8,size-8);
}
// Keep following the moving destination. Decay the initial angular error
// with a smoothstep so the new clip reaches its own velocity at the end.
// Reversing mid-transition starts from the last pose actually displayed.
static void ease(const Sample& s,const BYTE* target,bool start){
    auto& h=history;
    const int t=int(h.age),n=duration,den=n*n*n,weight=den-t*t*(3*n-2*t);
    for(unsigned bone=2;bone<=s.bones;++bone){
        BYTE* dst=h.displayed+4*bone;
        const BYTE* src=target+4*bone;
        BYTE flags=src[3]&0xc0;
        for(int k=0;k<3;++k){
            const int shift=2*k;
            const int b=src[k]|(((src[3]>>shift)&3)<<8);
            auto& delta=h.offset[bone-2][k];
            if(start){
                const int a=dst[k]|(((dst[3]>>shift)&3)<<8);
                delta=int16_t(((a-b+512)&1023)-512);
            }
            const int angle=(b+(delta*weight+(delta<0?-den/2:den/2))/den)&1023;
            dst[k]=BYTE(angle);flags|=BYTE((angle>>8)<<shift);
        }
        dst[3]=flags;
    }
}
static void prepare(PosePatches& patches){
    Sample s{};
    BYTE target[keyframe_bytes];
    if(!active()||stage<3||!efigs()||retro_panel::is_open()||quick_rematch::capturing()||
       !s.read()||!native_pose::fetch(s.address(),target,s.size())){reset();return;}
    auto& h=history;
    const auto& p=h.prior;
    const unsigned elapsed=s.tick-p.tick;
    auto seed=[&](){
        h.prior=s;h.moved=h.edge=h.pending_steer=false;h.age=0;
        memcpy(h.displayed,target,s.size());
    };
    if(!p.model||!s.same_actor(p)||p.bones!=s.bones||elapsed>1){seed();return;}
    // Exclude field warps. The movement statistics use this same 64-unit
    // discontinuity threshold in the engine's 20.12 coordinate system.
    int64_t distance=0;
    constexpr int64_t limit=64*4096;
    for(int i=0;i<3;++i){
        const int64_t d=int64_t(s.xyz[i])-p.xyz[i];
        if(d>=limit||d<=-limit){seed();return;}
        if(i<2)distance+=d*d;
    }
    if(distance>=limit*limit){seed();return;}
    const bool same=s==p;
    if(!elapsed&&(!same||s.cursor!=p.cursor)){seed();return;}
    const bool moved=distance>0,edge=moved!=h.moved;
    // Controls and displacement can lead or lag a clip switch by a tick.
    // Ignore unrelated clip cuts while stationary and continuous movement
    // (e.g. changing between walk and run without a start or stop).
    // Keep one still-unmatched press or release for one more tick. A
    // duplicate pose cannot consume it and a reversal cancels it.
    const bool steering_edge=s.direction!=p.direction&&s.direction!=moved;
    const bool pending=h.pending_steer&&s.direction==p.direction&&s.direction!=moved;
    const bool start=!same&&(edge||h.edge||steering_edge||pending);
    if(elapsed){
        if(!same)h.age=start?1:0;
        else if(h.age&&++h.age>=duration)h.age=0;
        h.prior=s;h.moved=moved;h.edge=edge;h.pending_steer=same&&steering_edge;
    }
    if(!h.age){memcpy(h.displayed,target,s.size());return;}
    ease(s,target,start);
    if(!apply(s,target,patches)){reset();return;}
    if(elapsed){++samples;if(start)++transitions;}
}
}
