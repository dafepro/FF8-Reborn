#pragma once

namespace incident_history {
// Keep only recent rendering decisions. Even a one-frame change matters during
// a fade or a menu transition. No image readback, formatting or I/O per frame.
struct Sample {
    ULONGLONG time;
    unsigned frame;
    std::array<int,12> values;
    double presented;
};
struct History {
    std::array<Sample,180> samples{};
    size_t next=0,count=0;
    void observe(ULONGLONG time,double presented=0){
        namespace bg=texture_dump::bg;
        const auto& f=current;
        samples[next]={time,state_frame,{f.mode,f.layout(),int(f.travel),int(f.opening),f.raster_rows,
            f.menu_edge,f.menu_top,f.menu_bottom,f.menu_half_width,bg::field_now,bg::active,bg::canvases_large},presented};
        next=(next+1)%samples.size();
        count=std::min(count+1,samples.size());
    }
    std::string describe(ULONGLONG time)const{
        std::string out="\nRecent frame changes (travel 0 none, 1 scene, 2 fade)\n"
                        "age_ms frame mode layout travel opening rows edge top bottom half_width field hd_active large_canvases\n";
        const Sample* prior=nullptr;
        // Calculate only when requested. Omit pauses between menu sessions,
        // scene switches and samples whose frame counter skipped a swap.
        double total=0,worst=0;
        unsigned intervals=0,slow=0;
        const Sample* last=nullptr;
        for(size_t i=count;i>0;--i){
            const auto& s=samples[(next+samples.size()-i)%samples.size()];
            if(time-s.time>4000)continue;
            if(last&&last->presented>0&&s.frame==last->frame+1&&s.values[0]==last->values[0]){
                const double dt=s.presented-last->presented;
                if(dt>0&&dt<.25){
                    total+=dt;worst=std::max(worst,dt);++intervals;
                    if(dt>.020)++slow;
                }
            }
            last=&s;
            if(prior&&prior->values==s.values&&i>1)continue;
            out+=std::to_string(time-s.time)+" "+std::to_string(s.frame);
            for(int value:s.values)out+=" "+std::to_string(value);
            out+='\n';prior=&s;
        }
        if(intervals){
            char text[160];
            snprintf(text,sizeof(text),"Recent timing: %u intervals, %.1f FPS, worst %.2f ms, %u over 20 ms\n",
                     intervals,intervals/total,worst*1000.,slow);
            out+=text;
        }
        return out;
    }
};
static History recent;
static void panel_frame(int w,int h){
    using namespace incident_report;
    auto& d=draft;
    if(d.pending){
        d.pending=false;
        GetLocalTime(&d.when);
        const auto time=GetTickCount64();
        d.details=incident_state::snapshot()+recent.describe(time);
        incident_frame::capture(w,h);
        d.has_picture=d.include_picture=incident_frame::ready;
        ++revision;
    }
    if(d.writing){
        // The button may have been pressed in a window callback. Read the
        // frozen image only here, with the game's rendering context current.
        finish(root(),d.include_picture?incident_frame::bmp():std::vector<unsigned char>{});
    }
}
}
