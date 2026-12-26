#define GEO_TEST
#undef NDEBUG
#include "../src/geometry.cpp"
#include <cassert>

using namespace geo;
using namespace retro_panel;
namespace ui=retro_panel_draw;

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
    assert(!card_keys::key(VK_F6)&&card_keys::key(VK_F7)==card_keys::rematch);
    {
        const unsigned action=card_keys::rematch;
        const unsigned chord=XINPUT_GAMEPAD_BACK|action;
        card_keys::context(false);
        assert(!card_chord(chord));
        card_keys::context(true);
        assert(!card_chord(XINPUT_GAMEPAD_BACK|XINPUT_GAMEPAD_X));
        assert(card_chord(chord)==action);
        pad_input(pad,0,chord,3,path,s);
        assert(card_keys::pending==action);
        card_keys::pending=0;
        pad_input(pad,0,chord,4,path,s);
        assert(!card_keys::pending);
        XINPUT_STATE input{};input.Gamepad.wButtons=WORD(chord);
        filter_game_pad(ERROR_SUCCESS,0,&input);
        assert(!input.Gamepad.wButtons);
        pad_input(pad,0,0,5,path,s);
        display_settings.menu_shortcut=chord;
        assert(!card_chord(chord));
        display_settings.menu_shortcut=controller_bindings::menu;
    }
    card_keys::context(false);
    assert(DeleteFileW(path));

    for(int i=0;i<=int(menu_locale::Language::Japanese);++i){
        menu_locale::language=menu_locale::Language(i);
        display_settings.card_target=card_recipes::elnoyle;
        int space=ui::design_width(Section::Gameplay)-3*ui::menu_gap;
        for(auto title:ui::section_names)space-=ui::text_width(menu_locale::text(title));
        assert(space>=4*24);
        const auto warning=ui::help(ModUpdate,s,update_available,false,L"");
        assert(warning.find(L"Quick Triad")!=std::wstring::npos);
        for(auto key:{L"Memory",L"Manual",L"Choose hand",L"Last hand",L"Hand selection",L"Use your last hand.",L"Pick five cards."}){
            const auto localized=menu_locale::text(key);
            for(auto ch:std::wstring(localized))assert(ui::glyph(ch).code==ch);
        }
        for(auto name:{L"Memory",L"Manual"})assert(ui::text_width(menu_locale::text(name))<=87);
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
