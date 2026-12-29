#pragma once
// Included inside hd_locomotion. When following a moving NPC, the engine
// switches to idle on a rejected step, then restarts the run clip at frame
// zero on each accepted step. Carry phase only across brief actor contacts.
// Never change a cursor, animation selector, body position or collision result.
static unsigned pauses=0,resumes=0;
struct Stride {
    static constexpr unsigned max_pause=8; // settle to idle after 133 ms
    ActorClip gait{};
    unsigned phase=0,step=0,blocked=0;
    bool shifted(const Sample& s)const{return gait==s&&phase!=s.cursor;}
    void begin(const Sample& s){
        *this={};
        if(s.moving_clip()&&s.length>16&&!(s.length&15)){
            gait=s;phase=s.cursor;
        }
    }
    bool pause(const Sample& s){
        if(!gait.model||s.clip!=Clip::idle||blocked>=max_pause||
           (!s.direction&&!field_steering::requested(s.actor,s.tick))||
           !field_contact::recent(s.actor,s.field_id,s.tick))return false;
        ++blocked;++pauses;
        return true;
    }
    bool advance(const Sample& s,const Sample& prior){
        if(!s.moving_clip()||!(gait==s)){begin(s);return false;}
        if(blocked){
            // Preserve the observed animation rate. On the first attempted
            // stride there may be no prior pair of moving frames yet.
            int16_t native=0;
            if(!step&&quick_rematch::read(s.actor+0x208,native)&&native>0&&native<=16)
                step=unsigned(native);
            phase=(phase+(step?step:8))%s.length;
            blocked=0;++resumes;
            return true;
        }
        const unsigned delta=(s.length+s.cursor-prior.cursor)%s.length;
        if(delta>32){begin(s);return false;} // a seek or a new scripted range
        if(delta&&delta<=16)step=delta;
        phase=(phase+delta)%s.length;
        return false;
    }
    // The normal subframe pass may already have patched one source frame.
    // In that case read its backup, never interpolate an interpolation.
    static bool original(const Sample& s,unsigned index,const PosePatches& patches,BYTE* out){
        const uint32_t address=s.data+index*s.size();
        for(unsigned i=0;i<patches.count;++i){
            const auto& p=patches.entries[i];
            if(p.address==address&&p.size==s.size()){memcpy(out,p.bytes,p.size);return true;}
            if(p.address<uint64_t(address)+s.size()&&address<uint64_t(p.address)+p.size)return false;
        }
        return native_pose::fetch(address,out,s.size());
    }
    bool sample(const Sample& s,const PosePatches& patches,BYTE* out)const{
        BYTE a[keyframe_bytes],b[keyframe_bytes];
        if(!original(s,phase>>4,patches,a))return false;
        if(phase&15){
            if(!original(s,((phase>>4)+1)%(s.length>>4),patches,b))return false;
            field_rotation::subframe(out,a,b,s.bones,phase&15);
        }else memcpy(out+8,a+8,s.size()-8);
        return true;
    }
};
