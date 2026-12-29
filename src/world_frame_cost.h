#pragma once
// Measure between world limiter exits. Keep this independent of WorldPacing:
// logging may reset counters at any time without changing the pacing decision.
struct WorldFrameCost {
    enum Mode {full,recovery,boost,native,modes};
    struct Tick {
        double draw=0,upload=0,update=0,sparse=0;
        unsigned pages=0,repeats=0,interleaved=0,patches=0;
    } tick;
    struct Timer {
        double& total;
        double begin;
        explicit Timer(double& seconds);
        ~Timer(){if(begin)total+=now()-begin;}
    };
    struct Window {
        unsigned count=0,over=0,gaps=0;
        double work=0,limiter=0,peak=0;
        Tick total;
        // Quarter-ms upper bounds. No allocation or sorting on the render thread.
        std::array<unsigned,401> bins{};
        double percentile(unsigned percent)const{
            unsigned seen=0;
            for(size_t i=0;i<bins.size();++i){
                seen+=bins[i];
                if(seen*100>=count*percent)return double(i)*.25;
            }
            return 0;
        }
    };
    std::array<Window,modes> windows{};
    Mode last=modes;
    double released=0;
    void leave(){released=0;last=modes;tick={};}
    void finish(Mode mode,double arrival,double end){
        if(last==mode&&released>0){
            auto& w=windows[mode];
            const double busy=arrival-released;
            // Keep load/focus stalls visible without folding them into normal ticks.
            if(busy>=0&&end>=arrival&&end-released<.1){
                ++w.count;w.over+=busy>1./60.;w.work+=busy;w.limiter+=end-arrival;
                w.peak=std::max(w.peak,busy);
                ++w.bins[size_t(std::ceil(busy*4000.))];
                auto& t=w.total;
                t.draw+=tick.draw;t.upload+=tick.upload;t.update+=tick.update;t.sparse+=tick.sparse;
                t.pages+=tick.pages;t.repeats+=tick.repeats;t.interleaved+=tick.interleaved;t.patches+=tick.patches;
            }else ++w.gaps;
        }
        tick={};last=mode;released=end;
    }
    template<class Write> void describe(Write write)const{
        static const char* const names[]={"60","adaptive 30","native 3x","native"};
        for(unsigned i=0;i<modes;++i){
            const auto& w=windows[i];
            if(!w.count&&!w.gaps)continue;
            const double scale=w.count?1000./w.count:0;
            const auto& t=w.total;
            char line[440];
            snprintf(line,sizeof(line),
                "world timing %s | %u ticks, %u over 16.67 ms, %u gaps | work ms avg %.2f p50 <=%.2f p95 <=%.2f max %.2f | limiter %.2f | inclusive ms update %.2f draw %.2f (sparse %.2f, %u passes) upload %.2f | %u pages, %u repeats (%u interleaved)\n",
                names[i],w.count,w.over,w.gaps,w.work*scale,w.percentile(50),w.percentile(95),
                w.peak*1000,w.limiter*scale,t.update*scale,t.draw*scale,t.sparse*scale,t.patches,
                t.upload*scale,t.pages,t.repeats,t.interleaved);
            write(line);
        }
    }
    template<class Write> void report(Write write){
        describe(write);
        for(auto& w:windows)if(w.count||w.gaps)w={};
    }
};
static WorldFrameCost world_cost;
inline WorldFrameCost::Timer::Timer(double& seconds):total(seconds),begin(world_cost.released?now():0){}
