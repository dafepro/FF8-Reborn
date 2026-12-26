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
    const int hidden_footer=ui::footer_top(page,false);

    display_settings.engine_ready=true;
    row=NextFilterShortcut;key(VK_DOWN);
    assert(row==QuickRewards&&ui::footer_top(page,false)==hidden_footer+ui::display_row);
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
    key(VK_DOWN);assert(row==MenuSize);
    key(VK_F8);assert(!is_open());
    assert(DeleteFileW(path));

    for(int i=0;i<=int(menu_locale::Language::Japanese);++i){
        menu_locale::language=menu_locale::Language(i);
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
    puts("Quick card rewards menu, controls, persistence and translations OK");
}
