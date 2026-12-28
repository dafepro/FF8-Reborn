#include "../src/hd_regions.h"
#include <cassert>
#include <cstdio>

template<int side>
static unsigned check(bool (&tiles)[side*side]){
    bool seen[side*side]{},copy[side*side];
    unsigned calls=0;
    for(int i=0;i<side*side;++i)copy[i]=tiles[i];
    upload_regions<side>(copy,[&](int x,int y,int w,int h){
        assert(w>0&&h>0&&x>=0&&y>=0&&x+w<=side&&y+h<=side);
        ++calls;
        for(int r=y;r<y+h;++r)for(int c=x;c<x+w;++c){
            const int at=r*side+c;
            assert(!seen[at]&&tiles[at]);
            seen[at]=true;
        }
    });
    for(int i=0;i<side*side;++i)assert(!copy[i]&&seen[i]==tiles[i]);
    return calls;
}
int main(){
    bool small[16],page[256]{};
    for(unsigned mask=0;mask<65536;++mask){
        for(int i=0;i<16;++i)small[i]=(mask>>i)&1;
        check<4>(small);
    }
    assert(check<16>(page)==0);
    for(int j=0;j<3;++j)for(int i=12;i<16;++i)page[j*16+i]=true;
    assert(check<16>(page)==1);
    page[255]=true;
    assert(check<16>(page)==2);
    for(auto& tile:page)tile=true;
    assert(check<16>(page)==1);
    std::puts("HD dirty regions verified on all 65,536 4x4 masks, edges and full pages.");
}
