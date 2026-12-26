#pragma once
// Draw the choice over the live Triple Triad picker, using Reborn's UI.
// The picker only accepts a choice after this surface is shown.
namespace hand_menu {
namespace picker=engine_rate::last_hand;
static Surface tile;
constexpr int left_width=120,split=124,width=275,height=116;
static void paint(retro_panel_draw::Canvas& c,const picker::Hand& cards,bool manual){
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
static bool visible(){return picker::menu_open();}
static void draw(int w,int h){
    auto& choice=picker::memory;
    if(w<32||h<32||!visible())return;
    static picker::Hand previous{};
    static bool manual=false;
    if(!tile.color||previous!=choice.hand||manual!=choice.manual){
        retro_panel_draw::Canvas canvas(width,height,width);
        if(!canvas.pixels)return;
        paint(canvas,choice.hand,choice.manual);
        if(!retro_panel_draw::upload(tile,canvas))return;
        previous=choice.hand;manual=choice.manual;
    }
    const auto fit=std::min(double(w-16)/width,double(h-16)/height);
    const auto preferred=std::max(1.,std::round(h/400.))*display_settings.menu_scale/100.;
    const double scale=std::min(preferred,fit);
    const int tw=int(std::lround(width*scale)),th=int(std::lround(height*scale));
    if(retro_panel_draw::blit(tile,0,(w-tw)/2,(h-th)/2,tw,th,1.f))choice.shown=true;
}
}
