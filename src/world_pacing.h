#pragma once
// A decision is made at the end of a window of world frames. The world clock
// applies it only at the start of a complete game tick, before any clock,
// route, camera or pose work. Never switch halfway through a pair of frames.
struct WorldPacing {
    bool reduced=false,pending=false;
    double released=0,work=0,elapsed=0;
    unsigned count=0,over=0;

    void clear_window(){work=elapsed=0;count=over=0;}
    void sample(double arrived,double finished){
        const double busy=arrived-released,span=finished-released;
        const bool valid=released>0&&busy>=0&&span>=busy&&span<.1;
        released=finished;
        // Loading, focus changes and debugger stops are not normal frames.
        if(!valid){clear_window();pending=false;return;}
        if(pending)return;
        work+=std::min(busy,1./30.);
        elapsed+=std::min(span,.050);
        if(busy>(reduced?.022:1./60.))++over;
        // At 60 require both a sustained shortfall and repeated overruns.
        // At 30 measure demand BEFORE our own sleep. A 60 Hz compositor
        // can occupy a whole 16.67 ms refresh even when the work fits.
        // Allow timer jitter, but require a longer window and few spikes.
        ++count;
        if(!reduced&&count>=24){
            pending=over>=4&&elapsed>count/55.;
            clear_window();
        }else if(reduced&&count>=36){
            pending=over<=3&&work<count/58.;
            clear_window();
        }
    }
    bool commit(bool midpoint){
        if(!pending||midpoint)return false;
        reduced=!reduced;pending=false;clear_window();
        return true;
    }
};
