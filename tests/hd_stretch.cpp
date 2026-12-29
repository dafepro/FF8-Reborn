// Byte-for-byte comparison with the original fixed-point bilinear filter.
// Optional --bench also times the former implementation on synthetic pages.
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
#if defined(__SSE2__)
#include <emmintrin.h>
#endif
using BYTE=unsigned char;
using std::size_t;
#include "../src/hd_stretch.h"

static void original(const BYTE* source,size_t line,int w,int h,BYTE* out){
    static std::vector<int> x0,x1,wx;x0.resize(2*w);x1.resize(2*w);wx.resize(2*w);
    for(int i=0;i<2*w;++i){const float s=(i+.5f)/2-.5f;const int a=int(floorf(s));wx[i]=int((s-a)*256+.5f);x0[i]=std::min(w-1,std::max(0,a));x1[i]=std::min(w-1,std::max(0,a+1));}
    for(int y=0;y<2*h;++y){
        const float s=(y+.5f)/2-.5f;const int a=int(floorf(s)),wy=int((s-a)*256+.5f);
        const BYTE* r0=source+size_t(std::min(h-1,std::max(0,a)))*line;const BYTE* r1=source+size_t(std::min(h-1,std::max(0,a+1)))*line;
        BYTE* o=out+size_t(y)*2*w*4;
        for(int x=0;x<2*w;++x,o+=4){
            const BYTE* p=r0+x0[x]*4;const BYTE* q=r0+x1[x]*4;const BYTE* r=r1+x0[x]*4;const BYTE* t=r1+x1[x]*4;const int f=wx[x];
            for(int k=0;k<4;++k)o[k]=BYTE(((p[k]*(256-f)+q[k]*f)*(256-wy)+(r[k]*(256-f)+t[k]*f)*wy)>>16);
        }
    }
}
static void verify(int w,int h,size_t padding,unsigned offset,bool bench=false){
    const size_t stride=size_t(w)*4+padding;
    std::vector<BYTE> src(offset+(h-1)*stride+w*4);
    uint32_t rng=461;
    for(auto& v:src){rng=rng*1664525+1013904223;v=BYTE(rng>>24);}
    std::vector<BYTE> a(offset+size_t(w)*h*16+25,0x9e),b=a;
    auto run=[&](auto method,std::vector<BYTE>& buffer){
        method(src.data()+offset,stride,w,h,buffer.data()+offset);
    };
    run(original,a);run(hd_stretch,b);
    assert(a==b);
    if(!bench)return;
    using Clock=std::chrono::steady_clock;
    std::array<double,7> slow{},fast{};
    for(size_t i=0;i<slow.size();++i){
        src[i+offset]^=0xa5;
        auto t0=Clock::now();run(original,a);
        auto t1=Clock::now();run(hd_stretch,b);
        auto t2=Clock::now();
        assert(a==b);
        slow[i]=std::chrono::duration<double,std::milli>(t1-t0).count();
        fast[i]=std::chrono::duration<double,std::milli>(t2-t1).count();
    }
    std::sort(slow.begin(),slow.end());std::sort(fast.begin(),fast.end());
    printf("%dx%d median original %.3f ms, optimized %.3f ms\n",w,h,slow[3],fast[3]);
}
int main(int argc,char** argv){
    for(int w=1;w<=33;++w)for(int h=1;h<=17;++h){
        verify(w,h,0,0);
        verify(w,h,(w+h)%13,(w+2*h)%16);
    }
    verify(1,2048,7,3);
    verify(2048,1,0,1);
    verify(257,241,5,7);
    verify(768,768,0,0);
    puts("HD part interpolation matches the original, including edges, padding and alpha.");
    if(argc>1&&!strcmp(argv[1],"--bench"))
        for(int w:{256,512,768,1024,1536,2048})verify(w,w,0,0,true);
}
