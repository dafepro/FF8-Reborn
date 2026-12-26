#define GEO_TEST
#undef NDEBUG
#include "../src/geometry.cpp"
#include <cassert>

using namespace geo;
namespace ct=engine_rate::card_tracker;
namespace ui=retro_panel_draw;

int main(){
    using namespace card_recipes;
    assert(!wcscmp(recipes[52].card,L"Elnoyle")&&recipes[52].need==10);
    assert(!wcscmp(recipes[52].reward,L"Energy Crystal")&&recipes[68].need==40);
    for(int id=0;id<110;++id){
        const auto& r=recipes[id];
        assert(*r.card&&r.need>0&&*r.reward);
        assert(level(change_card(id,1))==level(id));
        assert(change_card(change_card(id,-1),1)==id);
        for(auto ch:std::wstring(r.card)+r.reward)assert(ui::glyph(ch).code==ch);
        for(int side:{0,1})for(int mask=0;mask<32;++mask){
            std::array<BYTE,4096> page{};
            std::array<BYTE,115> stock{};
            auto put=[&](int at,uint32_t v){memcpy(&page[at],&v,4);};
            put(0x6f0,0x1dcd7c0);put(0x7c0,0x1dcda18);put(0xa20,0x535320);
            put(0x7d0,side);page[0x78c+side]=2;page[0x78c+(side^1)]=3;
            page[0xa18]=1;page[0xa24]=1;
            for(int i=0;i<5;++i){
                const int slot=0x7d8+((side^1)*5+i)*32;
                page[slot]=BYTE(mask&(1<<i)?id:(id+1)%110);
                page[slot+4]=1;page[slot+10]=BYTE(side);
                page[0x7d8+(side*5+i)*32]=BYTE(i<2&&id<77?id:(id+2)%110);
            }
            if(id<77)stock[id]=128+5;
            else{stock[id]=240;stock[110+(id-77)/8]=BYTE(1<<((id-77)%8));}
            int pending=-1;
            const auto inspect=[&]{return ct::inspect(page.data()+0x6f0,stock.data(),id,pending);};
            const auto before=page;
            const auto guide=inspect();
            assert(guide.target==id&&guide.owned==(id<77?7:1)&&guide.slots==unsigned(mask));
            assert(pending==-1&&page==before);
            put(0x768,0x1dcd7c0);put(0x6f0,0x1dcdc50);assert(inspect().target==-1);
            page=before;
            page[0x7b4]=1;assert(inspect().target==-1);
            page[0x7b4]=0;page[0xa18]=0;assert(inspect().target==-1);
            page[0xa18]=1;page[0xa24]=3;assert(inspect().target==-1);
            page[0xa24]=2;assert(inspect().target==-1&&pending==(mask?id:-1));
        }
        qol_notice::progress={id,7,0x15};
        auto p=qol_notice::place(640,480,50);
        assert(p.w<=640&&p.h<=430&&p.x>=0&&p.y>=0);
        ui::Canvas c(qol_notice::width(),qol_notice::height(),qol_notice::width());
        qol_notice::paint(c);
        if(id==52)assert(qol_notice::title==L"Elnoyle   7/10");
    }
    puts("All 110 Card Mod targets, both players, all prize positions and reward overlays passed.");
}
