#pragma once
// Included inside engine_rate after hd_locomotion. The field computes
// movement and interaction facing before this point. Change only the
// player's root rotation for the duration of the native pose builder.
namespace field_turn_pose {
using hd_locomotion::Sample;
static unsigned blends=0;
struct History {
    Sample prior;
    int target,shown,age,duration;
    bool steering;
};
static History history{};
static void reset(){history.prior.model=0;}

static int arc(int from,int to){return ((to-from+2048)&4095)-2048;}
static void advance(int target){
    auto& h=history;
    // Fine stick updates pass straight through. A discrete turn starts
    // from the last visible yaw, even if a previous turn was incomplete.
    const int delta=arc(h.shown,target);
    if(std::abs(arc(h.target,target))>=256){
        h.age=0;
        h.duration=4+std::abs(delta)/768;
    }
    h.target=target;
    if(!h.duration||!delta||h.age+1>=h.duration){
        h.shown=target;h.duration=0;return;
    }
    // Advance a smoothstep along the shortest remaining arc. Small changes
    // to the destination cannot restart the clock and trail the stick.
    const int n=h.duration;
    auto weight=[n](int t){return (n-t)*(n-t)*(n+2*t);};
    const int before=weight(h.age),after=weight(h.age+1);
    ++h.age;
    h.shown=(h.shown+(delta*(before-after)+(delta<0?-before/2:before/2))/before)&4095;
}
static bool unique_model(const Sample& s){
    // Distinct models can share a clip without sharing their root rotation.
    uint32_t table[32];
    if(!quick_rematch::read(models,table)||table[s.slot]!=s.model)return false;
    for(unsigned i=0;i<std::size(table);++i)if(i!=s.slot&&table[i]==s.model)return false;
    return true;
}
class Guard {
    uint32_t address=0;
    uint16_t *yaw=nullptr,original=0,written=0;
public:
    Guard(const Guard&)=delete;
    Guard& operator=(const Guard&)=delete;
    Guard(){
        if(!display_settings.hd_animations||!active()||stage!=3||!efigs()||
           retro_panel::is_open()||quick_rematch::capturing()){reset();return;}
        // EFIGS 27A98B..27AA15 converts (facing + 64) << 4 to Z yaw.
        // 87F170 writes XYZ at model+0x18, consumed by 88B05C. Skip custom
        // rotations and scripts that disable movement-to-facing transfer.
        Sample s{};
        uint8_t heading[3];uint16_t xyz[3];
        if(!s.read()||s.clip==field_motion::Clip::other||!quick_rematch::read(s.actor+0x23f,heading)||heading[1]||
           !quick_rematch::read(s.model+0x18,xyz)||xyz[0]||xyz[1]||
           (xyz[2]&4095)!=(((heading[2]+64)<<4)&4095)){reset();return;}
        auto& h=history;
        const auto& p=h.prior;
        const unsigned elapsed=s.tick-p.tick;
        const int target=xyz[2]&4095;
        auto seed=[&](){h={s,target,target,0,0,s.direction};};
        if(!p.model||!s.same_actor(p)||s.bones!=p.bones||elapsed>1){seed();return;}
        constexpr int64_t limit=64*4096;
        int64_t distance=0;
        for(int i=0;i<3;++i){
            const int64_t d=int64_t(s.xyz[i])-p.xyz[i];
            if(d>=limit||d<=-limit||(!elapsed&&d)){seed();return;}
            if(i<2)distance+=d*d;
        }
        if(distance>=limit*limit){seed();return;}
        if(!elapsed){
            if(!(s==p)||s.cursor!=p.cursor||h.target!=target){seed();return;}
        }else{
            // Native analog input can move without mapped D-pad bits.
            // Allow the idle clip on release. Discard stationary turns
            // and unrelated clip changes while no one is steering.
            const bool steering=s.direction||(s.clip!=field_motion::Clip::idle&&distance&&heading[0]==heading[2]);
            if(!steering&&(target!=h.target||(!(s==p)&&!h.steering))){seed();return;}
            advance(target);h.prior=s;h.steering=steering;
        }
        if(h.shown==target)return;
        address=s.model+0x1c;
        if((address&1)||!unique_model(s)){reset();return;}
        yaw=static_cast<uint16_t*>(native_pose::writable_guest(address,2));
        if(!yaw||*yaw!=xyz[2]){yaw=nullptr;reset();return;}
        original=*yaw;written=uint16_t((original&0xf000)|h.shown);
        *yaw=written;
        if(elapsed)++blends;
    }
    ~Guard(){
        if(!yaw)return;
        if(native_pose::writable_guest(address,2)==yaw&&*yaw==written)*yaw=original;
        else reset();
    }
};
}
