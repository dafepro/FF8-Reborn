#define GEO_TEST
#undef NDEBUG
#include "../src/geometry.cpp"
#include <cassert>

using namespace geo;
using namespace retro_panel;
namespace ui=retro_panel_draw;

static void optional_gameplay(const wchar_t* path,RetroSettings& s){
    namespace rate=engine_rate;
    using Site=rate::Site;
    const struct {Row id;Site site;} features[]={
        {ReuseHand,rate::last_hand::site},{QuickRematch,rate::quick_rematch::site},
        {Draw100,rate::battle_qol::draw_site},{GfAp,rate::battle_qol::ap_site}
    };
    // A mismatched call must never be redirected. A redirect failure also
    // leaves every other feature and frame rate control available.
    for(auto& feature:features)for(bool mismatch:{true,false}){
        unsigned attempts=0;
        rate::install_gameplay([&](const Site& site){return !mismatch||site.call!=feature.site.call;},
            [&](const Site& site){++attempts;return site.call!=feature.site.call;});
        assert(attempts==std::size(features)-mismatch);
        assert(editable(s,FPS)&&section_count()==4);
        for(auto id:gameplay_order)assert(editable(s,id)==(id!=feature.id));
        row=feature.id;handle_key(VK_RETURN,path,s); // A stale selection cannot alter saved options.
        assert(display_settings.reuse_hand&&display_settings.quick_rematch&&display_settings.draw_100&&
               display_settings.ap_multiplier==2);
    }
    const auto no=[](const Site&){return false;};
    const auto yes=[](const Site&){return true;};
    rate::install_gameplay(no,yes);
    row=QuickRewards;handle_key(VK_DOWN,path,s);
    assert(row==TargetLevel);
    Pad pad;
    pad_input(pad,0,XINPUT_GAMEPAD_DPAD_UP,1,path,s);
    pad_input(pad,0,0,2,path,s);
    assert(row==QuickRewards);
    rate::install_gameplay(yes,yes);
    for(auto id:gameplay_order)assert(editable(s,id));
}

int main(){
    wchar_t folder[MAX_PATH],path[MAX_PATH];
    assert(GetTempPathW(MAX_PATH,folder)&&GetTempFileNameW(folder,L"f8q",0,path));
    assert(number(path,L"Display",L"Wide",0));
    const auto saved=[&](){return GetPrivateProfileIntW(L"TripleTriad",L"QuickRewards",9,path);};
    auto& s=display_settings.retro;
    const auto key=[&](UINT k){handle_key(k,path,s);};
    display_settings.load(path);
    assert(display_settings.quick_rewards&&saved()==9);
    key(VK_F8);
    focus_section(Section::MenuSettings);

    // Unsupported engines skip the row, even if a stale selection reaches the handler.
    row=NextFilterShortcut;key(VK_DOWN);
    assert(row==MenuSize);
    row=QuickRewards;key(VK_RETURN);
    assert(display_settings.quick_rewards&&saved()==9);
    assert(section_count()==3);
    assert(display_settings.reuse_hand&&display_settings.quick_rematch&&display_settings.draw_100);
    assert(display_settings.card_target==52&&display_settings.ap_multiplier==2);

    display_settings.engine_ready=true;
    assert(section_count()==4);
    change_section(1);key(VK_RETURN);
    assert(page==Section::Gameplay&&row==QuickRewards);
    optional_gameplay(path,s);
    key(VK_RETURN);
    assert(!display_settings.quick_rewards&&saved()==0&&!dirty);
    display_settings.quick_rewards=true;
    display_settings.load(path);
    assert(!display_settings.quick_rewards&&!display_settings.wide);
    key(VK_RIGHT);assert(display_settings.quick_rewards&&saved()==1);
    key(VK_LEFT);assert(!display_settings.quick_rewards&&saved()==0);

    assert(SetFileAttributesW(path,FILE_ATTRIBUTE_READONLY));
    key(VK_RETURN);
    assert(save_failed()&&!display_settings.quick_rewards&&saved()==0);
    assert(SetFileAttributesW(path,FILE_ATTRIBUTE_NORMAL));
    Pad pad;
    pad_input(pad,0,XINPUT_GAMEPAD_A,1,path,s);
    pad_input(pad,0,0,2,path,s);
    assert(!save_failed()&&display_settings.quick_rewards&&saved()==1);
    key(VK_DOWN);assert(row==ReuseHand);key(VK_RETURN);
    key(VK_DOWN);assert(row==QuickRematch);key(VK_RETURN);
    key(VK_DOWN);assert(row==TargetLevel);
    for(int i=0;i<5;i++)key(VK_LEFT);
    assert(display_settings.card_target==-1);
    key(VK_DOWN);assert(row==Draw100);key(VK_LEFT);
    key(VK_DOWN);assert(row==GfAp);key(VK_RIGHT);
    assert(display_settings.ap_multiplier==4);
    display_settings.load(path);
    assert(display_settings.ap_multiplier==4&&display_settings.card_target==-1);
    assert(!display_settings.reuse_hand&&!display_settings.quick_rematch&&!display_settings.draw_100);
    assert(!display_settings.wide&&saved()==1);
    key(VK_RIGHT);assert(display_settings.ap_multiplier==1);
    key(VK_LEFT);assert(display_settings.ap_multiplier==4);
    key(VK_DOWN);assert(row==QuickRewards);
    for(int i=0;i<3;i++){key(VK_DOWN);key(VK_RETURN);}
    assert(row==TargetLevel&&display_settings.card_target==0);
    key(VK_DOWN);assert(row==TargetCard);key(VK_LEFT);
    display_settings.load(path);
    assert(display_settings.card_target==10);
    assert(display_settings.quick_rematch&&display_settings.reuse_hand);
    assert(number(path,L"Battle",L"GFAP",123)&&number(path,L"TripleTriad",L"CardTarget",110));
    display_settings.load(path);
    assert(display_settings.ap_multiplier==1&&display_settings.card_target==-1);
    key(VK_F8);assert(!is_open());
    assert(!panel_key(VK_F6)&&!panel_key(VK_F7)&&panel_key(VK_F8));
    for(WORD button:{XINPUT_GAMEPAD_X,XINPUT_GAMEPAD_Y}){
        const unsigned chord=XINPUT_GAMEPAD_BACK|button;
        pad_input(pad,0,chord,3,path,s);
        XINPUT_STATE input{};input.Gamepad.wButtons=WORD(chord);
        filter_game_pad(ERROR_SUCCESS,0,&input);
        assert(input.Gamepad.wButtons&button);
        assert(!is_open());
        pad_input(pad,0,0,5,path,s);
    }
    XINPUT_STATE stick{};
    stick.Gamepad.sThumbLY=-22000;
    filter_game_pad(ERROR_SUCCESS,1,&stick);
    assert(stick.Gamepad.sThumbLY==-22000&&!stick.Gamepad.wButtons);
    rematch_capture=true;
    filter_game_pad(ERROR_SUCCESS,1,&stick);
    assert(!stick.Gamepad.sThumbLY&&stick.Gamepad.wButtons==XINPUT_GAMEPAD_DPAD_DOWN);
    rematch_capture=false;
    // Either feature can have a saved fork choice while the other still
    // inherits a value from the upstream Cheats menu.
    assert(number(path,L"Cheats",L"Draw100",1)&&number(path,L"Cheats",L"GFAP",2));
    assert(number(path,L"Battle",L"GFAP",4));
    display_settings.load(path);
    assert(!display_settings.draw_100&&display_settings.ap_multiplier==4);
    assert(WritePrivateProfileStringW(L"Battle",L"Draw100",nullptr,path));
    display_settings.load(path);
    assert(display_settings.draw_100&&display_settings.ap_multiplier==4);
    assert(WritePrivateProfileStringW(L"Battle",L"GFAP",nullptr,path));
    assert(number(path,L"Cheats",L"Draw100",0)&&number(path,L"Cheats",L"GFAP",1));
    display_settings.load(path);
    assert(!display_settings.draw_100&&display_settings.ap_multiplier==1);
    assert(number(path,L"Cheats",L"GFAP",4));
    display_settings.load(path);assert(display_settings.ap_multiplier==4);
    assert(number(path,L"Cheats",L"GFAP",8));
    display_settings.load(path);assert(display_settings.ap_multiplier==1);
    assert(DeleteFileW(path));

    for(int i=0;i<=int(menu_locale::Language::Japanese);++i){
        menu_locale::language=menu_locale::Language(i);
        display_settings.card_target=card_recipes::elnoyle;
        int space=ui::design_width(Section::Gameplay)-3*ui::menu_gap;
        for(auto title:ui::section_names)space-=ui::text_width(menu_locale::text(title));
        assert(space>=4*24);
        const auto warning=ui::help(ModUpdate,s,update_available,false,L"");
        assert(warning.find(L"Quick Triad")!=std::wstring::npos);
        for(auto key:{L"Play again?",L"Finish",L"Rematch",L"Memory",L"Manual",L"Choose hand",L"Last hand",L"Hand selection",L"Use your last hand.",L"Pick five cards."}){
            const auto localized=menu_locale::text(key);
            for(auto ch:std::wstring(localized))assert(ui::glyph(ch).code==ch);
        }
        for(auto name:{L"Memory",L"Manual"})assert(ui::text_width(menu_locale::text(name))<=87);
        const auto unavailable=menu_locale::text(L"Unavailable");
        for(auto ch:std::wstring(unavailable))assert(ui::glyph(ch).code==ch);
        for(auto title:{L"Hand selection",L"Quick rematch",L"Draw to 100",L"GF ability points"})
            assert(ui::text_width(menu_locale::text(title))+5+ui::text_width(unavailable)<=ui::display_width-9-ui::left);
        assert(ui::text_width(menu_locale::text(L"Choose hand"))<=103);
        for(auto option:gameplay_order){
            const auto help=ui::help(option,s,update_idle,false,L"");
            assert(!help.empty());
            for(auto ch:help)assert(ui::glyph(ch).code==ch);
        }
        const auto label=menu_locale::text(L"Quick card rewards");
        const auto hint=ui::help(QuickRewards,s,update_idle,false,L"");
        if(i){
            assert(wcscmp(label,L"Quick card rewards"));
            assert(hint!=L"Collect all won cards at once after choosing prizes.");
        }
        for(auto ch:std::wstring(label)+hint)assert(ui::glyph(ch).code==ch);
        for(auto value:{L"On",L"Off"})
            assert(ui::text_width(label)+5+ui::text_width(menu_locale::text(value))<=ui::display_width-9-ui::left);
    }
    puts("Gameplay menu, controls, persistence and translations OK");
}
