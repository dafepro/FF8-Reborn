#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>
static double time_now=0;
static double now(){return time_now;}
static double cpu_now=0;
static double update_cpu_seconds(){return cpu_now;}
#include "../src/world_frame_cost.h"
int main(){
    using C=WorldFrameCost;
    auto& c=world_cost;
    c.finish(C::full,1,1);
    for(int i=0;i<100;++i){
        time_now=c.released;
        {C::Timer timer(c.tick.draw);time_now+=.001;}
        {
            C::Update update(c);
            {C::Timer timer(c.tick.draw);time_now+=.002;}
            {C::Timer timer(c.tick.upload);time_now+=.001;}
            {C::Timer timer(c.tick.texture_ops);time_now+=.0005;}
            time_now+=.003;cpu_now+=.004;
        }
        c.tick.pages=5;c.tick.repeats=3;c.tick.interleaved=1;
        c.finish(C::full,c.released+(i<90?.0101:.0201),c.released+.022);
    }
    auto& win=c.windows[C::full];
    assert(win.count==100&&win.over==10&&win.percentile(50)==10.25&&win.percentile(95)==20.25);
    assert(std::abs(win.total.draw-.3)<1e-7&&std::abs(win.limiter-1.09)<1e-7);
    assert(win.total.pages==500&&win.total.repeats==300&&win.total.interleaved==100);
    assert(win.total.updates==100&&win.total.cpu_samples==100&&std::abs(win.total.update_cpu-.4)<1e-7);
    assert(std::abs(win.total.update-.65)<1e-7&&std::abs(win.total.update_draw-.2)<1e-7);
    assert(std::abs(win.total.update_upload-.1)<1e-7&&std::abs(win.total.update_ops-.05)<1e-7);
    c.finish(C::full,4,4);assert(win.gaps==1&&win.count==100);
    c.finish(C::recovery,4.02,4.03);c.finish(C::recovery,4.04,4.06);
    c.finish(C::boost,4.07,4.08);c.finish(C::boost,4.09,4.10);
    assert(c.windows[C::recovery].count==1&&c.windows[C::boost].count==1);
    std::string lines;
    c.report([&](const char* line){lines+=line;});
    assert(lines.find("p95 <=20.25")!=std::string::npos&&lines.find("adaptive 30")!=std::string::npos);
    assert(lines.find("native 3x")!=std::string::npos&&win.count==0&&win.gaps==0);
    assert(lines.find("wall 6.50 thread CPU ~4.00")!=std::string::npos);
    c.finish(C::boost,4.11,4.12);assert(c.windows[C::boost].count==1);
    c.leave();c.finish(C::boost,4.13,4.14);assert(c.windows[C::boost].count==1);
    puts("World tick timing, limiter separation, percentiles, gaps and mode changes passed.");
}
