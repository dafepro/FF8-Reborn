#pragma once
// Both prompts are centered on screen using Reborn's menu scale.
namespace triad_menu {
namespace picker=engine_rate::last_hand;
namespace rematch=engine_rate::quick_rematch;
static Surface hand_tile,rematch_tile;
constexpr int left_width=120,split=124,width=275,height=116;
static void paint_hand(retro_panel_draw::Canvas& c,const picker::Hand& cards,bool manual){
    using namespace retro_panel_draw;
    using menu_locale::text;
    c.window(0,0,left_width,73);
    c.label(text(L"Choose hand"),10,5,left_width-7,21,0,mint);
    c.cursor(6,manual?48:27);
    c.label(text(L"Memory"),26,26,left_width-7,44,0,manual?ink:warning);
    c.label(text(L"Manual"),26,47,left_width-7,65,0,manual?warning:ink);
    c.window(0,77,left_width,height-79);
    c.paragraph(text(manual?L"Pick five cards.":L"Use your last hand."),10,82,left_width-8,2,ink);
    c.window(split,0,width-split-1,height-2);
    c.label(text(L"Last hand"),split+10,5,width-8,21,0,mint);
    for(int i=0;i<5;++i){
        const int y=24+i*16;
        const wchar_t digit[]={wchar_t(L'1'+i),0};
        c.label(digit,split+10,y,split+23,y+16,0,muted);
        c.label(card_recipes::recipes[cards[i]].card,split+27,y,width-8,y+16,0,ink);
    }
}
constexpr int rematch_width=155,rematch_height=77;
static void paint_rematch(retro_panel_draw::Canvas& c,bool finish){
    using namespace retro_panel_draw;
    using menu_locale::text;
    const int right=rematch_width-9;
    c.window(0,0,rematch_width-1,rematch_height-2);
    c.label(text(L"Play again?"),10,6,right,22,0,mint);
    c.cursor(6,finish?49:28);
    c.label(text(L"Rematch"),26,27,right,45,0,finish?ink:warning);
    c.label(text(L"Finish"),26,48,right,66,0,finish?warning:ink);
}
static bool visible(){return picker::menu_open()||rematch::menu_open();}
static bool center(Surface& tile,int w,int h){
    const auto fit=std::min(double(w-16)/tile.w,double(h-16)/tile.h);
    const auto preferred=std::max(1.,std::round(h/400.))*display_settings.menu_scale/100.;
    const double scale=std::min(preferred,fit);
    const int tw=int(std::lround(tile.w*scale)),th=int(std::lround(tile.h*scale));
    return retro_panel_draw::blit(tile,0,(w-tw)/2,(h-th)/2,tw,th,1.f);
}
static void draw(int w,int h){
    if(w<32||h<32||!visible())return;
    if(rematch::menu_open()){
        static bool finish=false;
        if(!rematch_tile.color||finish!=rematch::match.finish){
            retro_panel_draw::Canvas canvas(rematch_width,rematch_height,rematch_width);
            if(!canvas.pixels)return;
            paint_rematch(canvas,rematch::match.finish);
            if(!retro_panel_draw::upload(rematch_tile,canvas))return;
            finish=rematch::match.finish;
        }
        if(center(rematch_tile,w,h))rematch::presented();
        return;
    }
    auto& choice=picker::memory;
    static picker::Hand previous{};
    static bool manual=false;
    if(!hand_tile.color||previous!=choice.hand||manual!=choice.manual){
        retro_panel_draw::Canvas canvas(width,height,width);
        if(!canvas.pixels)return;
        paint_hand(canvas,choice.hand,choice.manual);
        if(!retro_panel_draw::upload(hand_tile,canvas))return;
        previous=choice.hand;manual=choice.manual;
    }
    if(center(hand_tile,w,h))picker::presented();
}
}
