#pragma once
// Included inside engine_rate. Smooth the change between two locomotion
// clips after the usual half-tick interpolation, only for the field player.
namespace hd_locomotion {
static unsigned transitions=0,samples=0;
static constexpr unsigned duration=6; // 100 ms, independent of clip speed
using field_motion::Clip;
struct Sample : ActorClip {
    Clip clip;
    bool walking()const{return clip==Clip::walk||clip==Clip::run;}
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
        clip=field_motion::classify(actor,header);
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
#include "field_stride.h"
struct History {
    Stride stride;
    Sample prior;
    bool moved,edge,pending_steer;
    unsigned age;
    BYTE displayed[keyframe_bytes],source[keyframe_bytes];
    int16_t arc[max_bones-1][3];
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
// Blend from the last visible pose to the live target. Adding the first
// frame's error to every later frame can swing a leg past both poses.
// Unwrap the target relative to its previous arc across the 180-degree seam.
static void ease(const Sample& s,const BYTE* target,bool start){
    auto& h=history;
    if(start)memcpy(h.source,h.displayed,s.size());
    const int t=int(h.age),n=duration,den=n*n*n,weight=t*t*(3*n-2*t);
    for(unsigned bone=2;bone<=s.bones;++bone){
        BYTE* dst=h.displayed+4*bone;
        const BYTE *from=h.source+4*bone,*to=target+4*bone;
        BYTE flags=to[3]&0xc0;
        for(int k=0;k<3;++k){
            const int shift=2*k;
            const int a=from[k]|(((from[3]>>shift)&3)<<8);
            const int b=to[k]|(((to[3]>>shift)&3)<<8);
            auto& arc=h.arc[bone-2][k];
            const int last=start?0:arc;
            arc=int16_t(last+(((b-a-last+512)&1023)-512));
            const int angle=(a+(arc*weight+(arc<0?-den/2:den/2))/den)&1023;
            dst[k]=BYTE(angle);flags|=BYTE((angle>>8)<<shift);
        }
        dst[3]=flags;
    }
}
static void prepare(PosePatches& patches){
    Sample s{};
    BYTE target[keyframe_bytes];
    if(!active()||stage!=3||!efigs()||retro_panel::is_open()||quick_rematch::capturing()||
       !s.read()||s.clip==Clip::other||!native_pose::fetch(s.address(),target,s.size())){reset();return;}
    auto& h=history;
    const auto& p=h.prior;
    const unsigned elapsed=s.tick-p.tick;
    auto seed=[&](){
        h.prior=s;h.moved=h.edge=h.pending_steer=false;h.age=0;
        h.stride.begin(s);memcpy(h.displayed,target,s.size());
    };
    if(!p.model||!s.same_actor(p)||p.bones!=s.bones||elapsed>1){seed();return;}
    int64_t distance=0;
    constexpr int64_t limit=64*4096;
    for(int i=0;i<3;++i){
        const int64_t d=int64_t(s.xyz[i])-p.xyz[i];
        if(d>=limit||d<=-limit||(!elapsed&&d)){seed();return;}
        if(i<2)distance+=d*d;
    }
    if(distance>=limit*limit){seed();return;}
    const bool same=s==p&&s.clip==p.clip;
    auto display=[&](){
        // Only the ten-bit angles are transferable across poses.
        for(unsigned i=11;i<s.size();i+=4)h.displayed[i]=(h.displayed[i]&63)|(target[i]&192);
        if(!apply(s,target,patches)){reset();return false;}
        return true;
    };
    if(!elapsed){
        if(!same||s.cursor!=p.cursor){seed();return;}
        if(h.age||h.stride.blocked||h.stride.shifted(s))display();
        return;
    }
    if(h.stride.pause(s)){
        h.prior=s;
        display();return;
    }
    const bool paused=h.stride.blocked!=0;
    const bool resumed=h.stride.advance(s,p);
    const bool shifted=h.stride.shifted(s);
    // An idle frame during a short obstruction is part of the same stride.
    // Releasing input or staying blocked long enough produces one real stop.
    bool start=false;
    const bool moved=distance>0,edge=moved!=h.moved;
    const bool steering_edge=s.direction!=p.direction&&s.direction!=moved;
    if(!resumed){
        if(paused)start=true;
        else if(s.clip!=Clip::unknown&&p.clip!=Clip::unknown)
            start=!same&&s.walking()!=p.walking();
        else{
            // Legacy or ambiguous selectors. Allow one tick of skew between
            // a press, the first displacement and the new clip.
            const bool pending=h.pending_steer&&s.direction==p.direction&&s.direction!=moved;
            start=!same&&(edge||h.edge||steering_edge||pending);
        }
    }
    if(start)h.age=1;
    else if(!same&&!resumed)h.age=0;
    else if(h.age&&++h.age>=duration)h.age=0;
    h.prior=s;h.moved=moved;h.edge=edge;h.pending_steer=same&&steering_edge;
    BYTE gait[keyframe_bytes];
    if(shifted&&!h.stride.sample(s,patches,gait)){seed();return;}
    const BYTE* pose=shifted?gait:target;
    if(h.age)ease(s,pose,start);
    else memcpy(h.displayed+8,pose+8,s.size()-8);
    if((h.age||shifted)&&display()&&h.age){++samples;if(start)++transitions;}
}
}
