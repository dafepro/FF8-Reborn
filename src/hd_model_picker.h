#pragma once
// The GL stream identifies a material, not an actor. Retain a pack content
// key, never a texture name, party index, or order of appearance. The game
// can reuse a texture name for someone else before the very next frame.
namespace hd_model_picker {
struct List {
    std::array<uint64_t,32> keys{};
    int count=0;
    int index(uint64_t key)const{
        for(int i=0;i<count;++i)if(keys[i]==key)return i;
        return -1;
    }
    void add(uint64_t key){
        if(!key||count>=int(keys.size())||index(key)>=0)return;
        int i=count++;
        while(i&&keys[i-1]>key){keys[i]=keys[i-1];--i;}
        keys[i]=key;
    }
};
static List next,visible;
static uint64_t chosen=0;
static unsigned revision=0;
static void present(bool field){
    if(!field)next={};
    if(next.keys!=visible.keys){visible=next;++revision;}
    next={};
}
static void load(const wchar_t* path){
    wchar_t value[20]{};
    chosen=0;
    if(GetPrivateProfileStringW(L"Display",L"HDModelKey",L"",value,20,path)!=16)return;
    uint64_t key=0;
    for(int i=0;i<16;++i){
        const auto c=value[i];
        if(c>=L'0'&&c<=L'9')key=key*16+c-L'0';
        else if(c>=L'A'&&c<=L'F')key=key*16+c-L'A'+10;
        else return;
    }
    chosen=key;
}
static bool save(const wchar_t* temp){
    wchar_t value[17]{};
    swprintf(value,17,L"%016llX",static_cast<unsigned long long>(chosen));
    return WritePrivateProfileStringW(L"Display",L"HDModelKey",value,temp)!=FALSE;
}
static uint64_t cycle(int step){
    if(!visible.count)return 0;
    const int index=display_settings.hd_models?visible.index(chosen):-1;
    if(index<0)return visible.keys[step<0?visible.count-1:0];
    return visible.keys[(index+step+visible.count)%visible.count];
}
static std::wstring label(){
    if(!display_settings.hd_models)return menu_locale::text(L"Off");
    const int i=visible.index(chosen);
    if(i<0)return menu_locale::text(L"On");
    return std::to_wstring(i+1)+L" / "+std::to_wstring(visible.count);
}
} // namespace hd_model_picker
