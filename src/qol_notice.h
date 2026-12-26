#pragma once
// Short-lived shortcut feedback shares one overlay with the prize guide.
// Only upload a new tile if the text or highlighted positions change.
namespace qol_notice {
using update_notice::Placement;
static Surface tile;
static std::wstring message,title,reward,feedback;
static ULONGLONG until=0;
static card_recipes::Progress progress;
static unsigned positions=0;
static bool changed=true;
static void show(const std::wstring& value){
    message=menu_locale::text(value.c_str());
    until=GetTickCount64()+2000;
}
static bool visible(){
    return card_recipes::valid(progress.target)||(!message.empty()&&GetTickCount64()<until);
}
static std::wstring count(card_recipes::Progress p){
    const auto& r=card_recipes::recipes[p.target];
    return std::wstring(r.card)+L"   "+std::to_wstring(p.owned)+L"/"+std::to_wstring(r.need);
}
static int width(){
    using retro_panel_draw::text_width;
    return 18+std::max({text_width(title.c_str())+(reward.empty()?0:76),text_width(reward.c_str()),text_width(feedback.c_str())});
}
static int height(){return reward.empty()?24:feedback.empty()?39:54;}
static Placement place(int w,int h,int occupied){
    const bool guide=card_recipes::valid(progress.target);
    const auto next=guide?count(progress):message;
    const auto item=guide?card_recipes::recipes[progress.target].reward:L"";
    const auto hint=guide&&GetTickCount64()<until?message.c_str():L"";
    if(next!=title||item!=reward||hint!=feedback||positions!=progress.slots){
        title=next;reward=item;feedback=hint;positions=progress.slots;changed=true;
    }
    return update_notice::place_tile(w,h,occupied,width(),height());
}
static void paint(retro_panel_draw::Canvas& c){
    using namespace retro_panel_draw;
    const int w=width();
    c.window(0,0,w-1,height()-2);
    c.label(title.c_str(),9,4,w-8,18,0,ink);
    if(reward.empty())return;
    c.label(reward.c_str(),9,19,w-8,34,0,mint);
    if(!feedback.empty())c.label(feedback.c_str(),9,34,w-8,49,0,ink);
    // Prizes are arranged from left to right on the trade screen.
    for(int i=0;i<5;++i){
        const int x=w-74+i*13;
        const bool found=(positions&(1u<<i))!=0;
        c.box(x,5,x+11,18,found?warning:track);
        const wchar_t digit[]={wchar_t(L'1'+i),0};
        c.label(digit,x+(11-text_width(digit))/2,4,x+11,18,0,found?text_shadow:muted);
    }
}
static bool draw(GLuint target,Placement p){
    if(p.w<=0||p.h<=0)return false;
    if(changed||!tile.color){
        retro_panel_draw::Canvas c(width(),height(),width());
        if(!c.pixels)return false;
        paint(c);
        if(!retro_panel_draw::upload(tile,c))return false;
        changed=false;
    }
    return retro_panel_draw::blit(tile,target,p.x,p.y,p.w,p.h,1.f);
}
}
