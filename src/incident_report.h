#pragma once

// Owned by the GLFW thread. A draft lives only for the current menu visit.
// This path never calls the online reporter or writes the player's notes to a log.
namespace incident_report {
enum View { closed, editing, complete };
enum Option { note, picture, checkpoint, save, cancel };
constexpr size_t limit=2048;
struct Draft {
    View view=closed;
    Option option=note;
    bool pending=false,writing=false,has_picture=false,include_picture=false,include_save=false;
    SYSTEMTIME when{};
    std::string details;
    incident_save::Save disk;
    std::wstring text,folder;
    size_t caret=0;
    const wchar_t* error=nullptr;
};
static Draft draft;
static unsigned revision=0;
static bool visible(){return draft.view!=closed;}
static void reset(bool opening=false){
    draft={};draft.pending=opening;++revision;
}
static void begin(incident_save::Save disk){
    draft.disk=std::move(disk);
    draft.view=editing;draft.option=note;draft.error=nullptr;
    draft.include_save=false;draft.include_picture=draft.has_picture;
    ++revision;
}
static bool typing(){return draft.view==editing&&!draft.writing&&draft.option==note;}
static bool high(wchar_t c){return c>=0xd800&&c<=0xdbff;}
static bool low(wchar_t c){return c>=0xdc00&&c<=0xdfff;}
static void character(wchar_t ch){
    if(!typing()||(ch<32&&ch!=L'\n')||ch==127)return;
    auto& d=draft;
    if(d.text.size()>=limit||(high(ch)&&d.text.size()+2>limit))return;
    d.text.insert(d.caret,1,ch);++d.caret;d.error=nullptr;++revision;
}
static void paste(HWND window){
    if(!typing()||!OpenClipboard(window))return;
    HANDLE h=GetClipboardData(CF_UNICODETEXT);
    if(h){
        const auto p=static_cast<const wchar_t*>(GlobalLock(h));
        if(p){
            const size_t n=std::min<size_t>(GlobalSize(h)/sizeof(wchar_t),limit*2);
            for(size_t i=0;i<n&&p[i]&&draft.text.size()<limit;++i)
                character(p[i]==L'\t'?L' ':p[i]);
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
}
static void key(UINT k){
    auto& d=draft;
    if(d.writing)return;
    ++revision;
    if(k==VK_ESCAPE||k==VK_F8){d.view=closed;return;}
    if(d.view==complete){
        if(k==VK_UP||k==VK_DOWN||k==VK_TAB)d.option=d.option==cancel?save:cancel;
        if(k==VK_RETURN){
            if(d.option==cancel)d.view=closed;
            else if(INT_PTR(ShellExecuteW(nullptr,L"open",d.folder.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)
                d.error=L"Couldn't open the folder. Your files are saved.";
        }
        return;
    }
    if(k==VK_UP||k==VK_DOWN||k==VK_TAB){
        const int step=k==VK_UP?-1:1;
        do{d.option=Option((int(d.option)+step+5)%5);}
        while((d.option==picture&&!d.has_picture)||(d.option==checkpoint&&d.disk.name.empty()));
    }else if(d.option==note){
        auto& i=d.caret;
        if(k==VK_RETURN)d.option=save;
        if(k==VK_HOME)i=0;
        if(k==VK_END)i=d.text.size();
        if((k==VK_LEFT||k==VK_BACK)&&i){
            const auto end=i--;
            if(i&&low(d.text[i])&&high(d.text[i-1]))--i;
            if(k==VK_BACK)d.text.erase(i,end-i);
        }
        if((k==VK_RIGHT||k==VK_DELETE)&&i<d.text.size()){
            const size_t n=high(d.text[i])&&i+1<d.text.size()&&low(d.text[i+1])?2:1;
            if(k==VK_DELETE)d.text.erase(i,n);else i+=n;
        }
    }else if(k==VK_RETURN||k==VK_LEFT||k==VK_RIGHT){
        d.error=nullptr;
        if(d.option==picture&&d.has_picture)d.include_picture=!d.include_picture;
        if(d.option==checkpoint&&!d.disk.name.empty())d.include_save=!d.include_save;
        if(k==VK_RETURN&&d.option==save)d.writing=true;
        if(k==VK_RETURN&&d.option==cancel){
            d.view=closed;d.text.clear();d.caret=0;
        }
    }
}
static std::string utf8(const std::wstring& text){
    const int n=WideCharToMultiByte(CP_UTF8,0,text.data(),int(text.size()),nullptr,0,nullptr,nullptr);
    std::string bytes(n,'\0');
    if(n)WideCharToMultiByte(CP_UTF8,0,text.data(),int(text.size()),bytes.data(),n,nullptr,nullptr);
    return bytes;
}
static std::wstring root(){
    wchar_t local[MAX_PATH]{};
    if(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,local)!=S_OK)return {};
    std::wstring dir=local;
    for(const auto part:{L"\\FF8-Reborn",L"\\BugReports"}){
        dir+=part;
        if(!CreateDirectoryW(dir.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)return {};
        if(!incident_save::directory(dir))return {};
    }
    return dir;
}
static bool write_new(const std::wstring& path,const void* bytes,size_t size){
    HANDLE h=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    DWORD count=0;
    const bool ok=WriteFile(h,bytes,DWORD(size),&count,nullptr)&&count==size;
    if(CloseHandle(h)&&ok)return true;
    DeleteFileW(path.c_str());return false;
}
// Use an exclusive directory per report, including repeated saves in the same second.
static std::wstring create_folder(const std::wstring& base,const std::wstring& stamp){
    if(base.empty()||!incident_save::directory(base))return {};
    for(int i=0;i<100;++i){
        const auto name=base+L"\\"+stamp+(i?L"-"+std::to_wstring(i):L"");
        if(CreateDirectoryW(name.c_str(),nullptr))return name;
        if(GetLastError()!=ERROR_ALREADY_EXISTS)break;
    }
    return {};
}
static const wchar_t* store(Draft& d,const std::wstring& base,const std::vector<unsigned char>& image){
    if(d.include_picture&&image.empty())return L"Couldn't read the image. Turn off Screenshot to save without it.";
    const auto& t=d.when;
    char stamp[32]{};
    std::snprintf(stamp,sizeof(stamp),"%04d-%02d-%02d_%02d-%02d-%02d",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);
    std::string body="FF8 Reborn | Local bug report\nMenu opened (local time) ";
    body+=stamp;
    body+="\nScreenshot ";body+=d.include_picture?"scene.bmp":"off";
    body+="\nLatest manual save ";body+=d.include_save?incident_save::label(d.disk):"off";
    body+="\n\nPlayer notes\n";body+=d.text.empty()?"(none)":utf8(d.text);
    body+="\n\nGame state at menu open\n";body+=d.details;
    const auto dir=create_folder(base,std::wstring(stamp,stamp+strlen(stamp)));
    if(dir.empty())return L"Couldn't create a local report folder. Check available space and permissions.";
    const auto report=dir+L"\\report.txt",scene=dir+L"\\scene.bmp";
    const bool written=write_new(report,body.data(),body.size());
    const bool pictured=written&&d.include_picture&&write_new(scene,image.data(),image.size());
    const bool files=written&&(!d.include_picture||pictured);
    if(files&&(!d.include_save||incident_save::copy(d.disk,dir))){
        d.folder=dir;return nullptr;
    }
    if(pictured)DeleteFileW(scene.c_str());
    if(written)DeleteFileW(report.c_str());
    RemoveDirectoryW(dir.c_str());
    return files?L"Save changed or unavailable. Turn off Attach save and try again.":
                 L"Couldn't write the report. Check available space and try again.";
}
static void finish(const std::wstring& base,const std::vector<unsigned char>& image){
    draft.error=store(draft,base,image);
    draft.writing=false;++revision;
    if(!draft.error){
        draft.view=complete;draft.option=cancel;
        draft.text.clear();draft.caret=0;
    }
}
} // namespace incident_report
