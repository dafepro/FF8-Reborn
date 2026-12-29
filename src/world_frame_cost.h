#pragma once
// Measure between world limiter exits. Keep this independent of WorldPacing:
// logging may reset counters at any time without changing the pacing decision.
struct WorldFrameCost {
    enum Mode {full,recovery,boost,native,modes};
    struct Tick {
        double draw=0,upload=0,update=0,sparse=0;
        double update_cpu=0,update_draw=0,update_upload=0,texture_ops=0,update_ops=0;
        unsigned updates=0,cpu_samples=0;
        unsigned pages=0,repeats=0,interleaved=0,patches=0;
    } tick;
    struct Timer {
        double& total;
        double begin;
        explicit Timer(double& seconds);
        ~Timer(){if(begin)total+=now()-begin;}
    };
    // Only charge graphics calls actually nested in world_update to it.
    // Other calls (e.g. overlays and swaps) still appear in the tick totals.
    struct Update {
        Tick& tick;
        double begin,cpu,draw,upload,ops;
        explicit Update(WorldFrameCost& cost):tick(cost.tick),begin(cost.released?now():0),
            cpu(begin?update_cpu_seconds():-1),draw(tick.draw),upload(tick.upload),ops(tick.texture_ops){}
        ~Update(){
            if(!begin)return;
            const double end=now(),used=update_cpu_seconds();
            tick.update+=end-begin;++tick.updates;
            if(cpu>=0&&used>=cpu){tick.update_cpu+=used-cpu;++tick.cpu_samples;}
            tick.update_draw+=tick.draw-draw;tick.update_upload+=tick.upload-upload;
            tick.update_ops+=tick.texture_ops-ops;
        }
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
                t.update_cpu+=tick.update_cpu;t.updates+=tick.updates;t.cpu_samples+=tick.cpu_samples;
                t.update_draw+=tick.update_draw;t.update_upload+=tick.update_upload;t.update_ops+=tick.update_ops;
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
            if(t.updates){
                const double ms=1000./t.updates;
                snprintf(line,sizeof(line),
                    "world update %s | %u calls | ms/update wall %.2f thread CPU ~%.2f (%u samples) | inside update: draw %.2f full upload %.2f other texture calls %.2f\n",
                    names[i],t.updates,ms*t.update,t.cpu_samples?1000.*t.update_cpu/t.cpu_samples:0.,
                    t.cpu_samples,ms*t.update_draw,ms*t.update_upload,ms*t.update_ops);
                write(line);
            }
        }
    }
    template<class Write> void report(Write write){
        describe(write);
        for(auto& w:windows)if(w.count||w.gaps)w={};
    }
};
static WorldFrameCost world_cost;
inline WorldFrameCost::Timer::Timer(double& seconds):total(seconds),begin(world_cost.released?now():0){}
