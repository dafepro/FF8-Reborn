// Byte parity with the original 8.8 interpolation, including mixed HD pages,
// arbitrary alpha, outer edges, and updates that must leave other tiles alone.
#define GEO_TEST
#undef NDEBUG
#include "../src/geometry.cpp"
#include <cassert>

namespace td=geo::texture_dump;
using Bytes=std::vector<BYTE>;
static unsigned seed=42;
static BYTE next_byte(){seed=1664525u*seed+1013904223u;return BYTE(seed>>24);}
static Bytes page(256*256*4),pack(td::HTILE*256);
static uint32_t tiles[256];
static bool dirty[256];
static void reference(BYTE* output,bool partial){
    const auto at=[](int x){return std::clamp(x,0,255);};
    for(int y=0;y<td::HD;++y)for(int x=0;x<td::HD;++x){
        const int tile=(y/64)*16+x/64;
        if(partial&&!dirty[tile])continue;
        const int l=(x+2)/4-1,t=(y+2)/4-1,wx=((x+2)%4)*64+32,wy=((y+2)%4)*64+32;
        const auto get=[&](int u,int v){return page.data()+(at(v)*256+at(u))*4;};
        const auto a=get(l,t),b=get(l+1,t),c=get(l,t+1),d=get(l+1,t+1);
        auto out=output+(y*td::HD+x)*4;
        for(int k=0;k<4;++k)out[k]=BYTE(((a[k]*(256-wx)+b[k]*wx)*(256-wy)+(c[k]*(256-wx)+d[k]*wx)*wy)>>16);
        const int most=std::max({a[3],b[3],c[3],d[3]});out[3]=out[3]*2>=most?BYTE(most):0;
        if(tiles[tile]==0xffffffffu)continue;
        const BYTE* block=pack.data()+td::HTILE*tiles[tile]+10*((y%64)/4*16+(x%64)/4);
        const int code=(block[6+y%4]>>(2*(x%4)))&3;
        for(int k=0;k<3;++k){
            const int v=block[k],w=block[3+k];
            out[2-k]=BYTE(code==0?v:code==1?w:code==2?(2*v+w+1)/3:(v+2*w+1)/3);
        }
    }
}
static void run(int pasted,bool partial,int alpha,bool flat=false){
    for(unsigned i=0;i<page.size();++i)page[i]=i%4==3&&alpha>=0?BYTE(alpha):next_byte();
    for(int i=0;i<256;++i){tiles[i]=(i*53)%256<pasted?i:0xffffffffu;dirty[i]=i%49==0||i==255;}
    if(flat){
        for(size_t n=0;n<page.size();n+=4){
            page[n]=93;page[n+1]=252;page[n+2]=7;page[n+3]=BYTE(alpha);
        }
        // Changes in the sampling halo must still reach the next tile.
        page[(15*256+15)*4]^=255;
        page[(16*256+32)*4+3]^=255;
        page[(239*256+239)*4+2]^=255;
    }
    Bytes expected(td::HD*td::HD*4,77),actual=expected;
    reference(expected.data(),partial);
    const auto assemble=[&]{assert(td::hd_assemble(page.data(),tiles,actual.data(),partial?dirty:nullptr));};
    assemble();assert(actual==expected);
    if(pasted==256&&!partial&&alpha==255){
        // The individual texture path decodes the same tile at a tight stride.
        constexpr int side=td::HT*td::HS;
        Bytes tile(side*side*4,77);
        td::hd_decode_tile<false>(pack.data(),tile.data(),side,255);
        for(int y=0;y<side;++y)
            assert(!memcmp(tile.data()+y*side*4,expected.data()+y*td::HD*4,side*4));
    }
#ifdef HD_BENCHMARK
    double runs[11];
    for(double& ms:runs){
        const auto begin=td::hd_now();
        for(int rep=0;rep<3;++rep)assemble();
        ms=1000*(td::hd_now()-begin)/3;
    }
    std::sort(std::begin(runs),std::end(runs));
    printf("%d pack tiles, %s, alpha %d: %.3f ms median\n",pasted,partial?"7 dirty":"full",alpha,runs[5]);
#endif
}
static void check_tile_keys(){
    uint64_t v=1;
    for(auto& w:td::hd_weight){w=v;v*=0x9E3779B97F4A7C15ULL;}
    for(int stride:{64,67,1024,1032}){
        Bytes storage(1+16*stride);BYTE* tile=storage.data()+1;
        for(int round=0;round<32;++round){
            for(auto& b:storage)b=round>2?next_byte():BYTE(round*127);
            if(round==1)tile[15*stride+15*4]^=8;
            if(round==2)for(int y=0;y<16;++y)for(int x=0;x<16;++x)
                tile[y*stride+x*4+3]=next_byte();
            const auto pixel=[&](int x,int y){
                const BYTE* p=tile+y*stride+x*4;
                return (p[2]>>3)|((p[1]>>3)<<5)|((p[0]>>3)<<10);
            };
            uint64_t key=0;int detail=0;
            for(int y=0;y<16;++y)for(int x=0;x<16;++x){
                const auto q=pixel(x,y);
                key+=uint64_t(q)*td::hd_weight[y*16+x];
                detail+=(x&&q!=pixel(x-1,y))+(y&&q!=pixel(x,y-1));
            }
            int actual=-1;
            assert(td::hd_tile_key(tile,stride,actual)==key&&detail==actual);
        }
    }
}
int main(){
    check_tile_keys();
    for(auto& byte:pack)byte=next_byte();
    // Exercise all 256 selector patterns with boundary and rounded endpoints.
    for(unsigned i=0;i<256;++i){
        BYTE block[10]={0,255,4,255,1,3,BYTE(i),BYTE(~i),0xe4,0x1b};
        memcpy(pack.data()+10*i,block,sizeof(block));
    }
    td::hd_file=CreateFileA("hd-test-tiles.tmp",GENERIC_READ|GENERIC_WRITE,0,nullptr,CREATE_NEW,
                             FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
    DWORD written=0;assert(td::hd_file!=INVALID_HANDLE_VALUE);
    assert(WriteFile(td::hd_file,pack.data(),DWORD(pack.size()),&written,nullptr)&&written==pack.size());
    run(20,false,-1);run(20,false,255);run(0,false,0);run(256,false,255);run(256,false,-1);run(20,true,-1);
    run(256,false,0);run(256,false,127);run(256,true,127);run(256,true,-1);
    run(0,false,0,true);run(0,false,255,true);run(20,false,127,true);run(0,true,127,true);
    CloseHandle(td::hd_file);
    puts("HD pages and individual tiles match the scalar reference.");
}
