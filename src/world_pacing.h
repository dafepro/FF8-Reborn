#pragma once
// A decision is made at the end of a window of world frames. The world clock
// applies it only at the start of a complete game tick, before any clock,
// route, camera or pose work. Never switch halfway through a pair of frames.
struct WorldPacing {
    bool reduced=false,pending=false;
    double released=0,work=0,elapsed=0;
    unsigned count=0,over=0;
    bool settling=true;
    double first_half=0;
    // Windows at the current rate. A failed recovery extends the wait
    // between trials to 2, 4, then 8 windows of 36 original ticks.
    unsigned windows=0,retry=0,cooldown=0;

    void clear_window(){work=elapsed=0;count=over=0;}
    void sample(double arrived,double finished,bool allow_probe=true){
        const double busy=arrived-released,span=finished-released;
        const bool valid=released>0&&busy>=0&&span>=busy&&span<.1;
        released=finished;
        // Loading, focus changes and debugger stops are not normal frames.
        if(!valid){
            clear_window();pending=false;windows=0;
            settling=!reduced&&!retry;
            return;
        }
        if(pending)return;
        work+=std::min(busy,1./30.);
        elapsed+=std::min(span,.050);
        if(busy>(reduced?.022:1./60.))++over;
        ++count;
        if(!reduced){
            // End a clearly overloaded trial early. Otherwise apply the
            // normal sustained-miss test, including during the first visit.
            if(retry&&!windows&&count==12&&over>=6&&elapsed>count/48.){
                pending=true;
                return;
            }
            if(settling&&count==12)first_half=elapsed;
            if(count<24)return;
            pending=over>=4&&elapsed>count/55.;
            // Loading a map can stall the first few frames. Only in the
            // first window after entry or a pause, check whether the last
            // twelve frames already sustained 58 FPS before dropping to 30.
            if(settling&&allow_probe&&elapsed-first_half<=12./58.)pending=false;
            settling=false;
            if(!pending&&retry&&++windows>=5)retry=0; // two seconds at 60
        }else{
            if(count<36)return;
            // Measure demand before our own sleep. A 60 Hz compositor can
            // occupy one full refresh even when the render work fits.
            const bool light=over<=3&&work<count/58.;
            if(!allow_probe)pending=light; // trains keep the strict test
            else{
                // At 30 every frame does the full world update. At 60 the
                // inserted frame skips roaming objects and texture animation.
                // Try that cadence when full ticks leave at least 9 ms on
                // average for the midpoint and the 30 Hz clock is keeping up.
                const bool room=work<count*.024&&elapsed<count*.035;
                windows=room?windows+1:0;
                if(cooldown)--cooldown;
                else if(light||windows>=3){
                    pending=true;
                    if(!retry)retry=1;
                }
            }
        }
        clear_window();
    }
    bool commit(bool midpoint){
        if(!pending||midpoint)return false;
        reduced=!reduced;pending=false;clear_window();
        windows=0;
        if(reduced&&retry){
            retry=std::min(8u,retry*2);
            cooldown=retry-1; // the final window can schedule the next trial
        }
        return true;
    }
};
