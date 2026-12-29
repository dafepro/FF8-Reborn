#pragma once
// Doubling a texture places each output sample a quarter of a texel from
// its nearest source centre. Weight the two neighbours 3:1 on each axis,
// clamping at the outer edges. Keep all four channels and round down once.
static void hd_stretch(const BYTE* source,size_t line,int w,int h,BYTE* out){
    if(w<=0||h<=0)return;
    for(int y=0;y<2*h;++y){
        const int row=y/2;
        const int neighbour=(y&1)?std::min(h-1,row+1):std::max(0,row-1);
        const BYTE* a=source+size_t(row)*line;
        const BYTE* b=source+size_t(neighbour)*line;
        BYTE* dst=out+size_t(y)*w*8;
        for(int k=0;k<4;++k){
            dst[k]=BYTE((3*a[k]+b[k])>>2);
            dst[w*8-4+k]=BYTE((3*a[w*4-4+k]+b[w*4-4+k])>>2);
        }
        int x=0;
#if defined(__SSE2__)
        // Two adjacent pairs share a texel. Load exactly eight bytes
        // from each row at each position, including on unaligned rows.
        const auto vertical=[&](int i){
            const auto p=_mm_unpacklo_epi8(_mm_loadl_epi64((const __m128i*)(a+4*i)),_mm_setzero_si128());
            const auto q=_mm_unpacklo_epi8(_mm_loadl_epi64((const __m128i*)(b+4*i)),_mm_setzero_si128());
            return _mm_add_epi16(_mm_add_epi16(p,q),_mm_slli_epi16(p,1));
        };
        for(;x+2<w;x+=2){
            const auto l=vertical(x),r=vertical(x+1);
            const auto sum=_mm_add_epi16(l,r);
            const auto left=_mm_srli_epi16(_mm_add_epi16(sum,_mm_slli_epi16(l,1)),4);
            const auto right=_mm_srli_epi16(_mm_add_epi16(sum,_mm_slli_epi16(r,1)),4);
            const auto pixels=_mm_packus_epi16(_mm_unpacklo_epi64(left,right),_mm_unpackhi_epi64(left,right));
            _mm_storeu_si128((__m128i*)(dst+8*x+4),pixels);
        }
#endif
        for(;x+1<w;++x){
            for(int k=0;k<4;++k){
                const int i=4*x+k;
                const int l=3*a[i]+b[i],r=3*a[i+4]+b[i+4];
                dst[8*x+4+k]=BYTE((3*l+r)>>4);
                dst[8*x+8+k]=BYTE((l+3*r)>>4);
            }
        }
    }
}
