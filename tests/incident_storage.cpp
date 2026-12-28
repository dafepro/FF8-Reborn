#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <cassert>
namespace geo {
#include "../src/incident_save.h"
#include "../src/incident_report.h"
}
using namespace geo::incident_report;

static bool missing(const std::wstring& path){
    return GetFileAttributesW(path.c_str())==INVALID_FILE_ATTRIBUTES&&GetLastError()==ERROR_FILE_NOT_FOUND;
}
static std::string read_bytes(const std::wstring& path){
    HANDLE h=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    assert(h!=INVALID_HANDLE_VALUE);
    char bytes[8192];
    DWORD count=0;
    assert(ReadFile(h,bytes,sizeof(bytes),&count,nullptr)&&count<sizeof(bytes));
    assert(CloseHandle(h));
    return std::string(bytes,count);
}
static void open_form(const geo::incident_save::Save& disk){
    reset();
    draft.when={2026,12,0,27,14,5,9,0};
    draft.details="field=123\nfps=60\n";
    draft.has_picture=true;
    begin(disk);
    assert(typing()&&draft.include_picture&&!draft.include_save);
    for(wchar_t c:std::wstring(L"Slot 2\ncaf\u00e9 \u4e2d \U0001f50e"))character(c);
}
static void submit(const std::wstring& reports,const std::vector<unsigned char>& image){
    if(draft.option==note)key(VK_RETURN);
    assert(draft.option==save);
    key(VK_RETURN);
    assert(draft.writing);
    finish(reports,image);
    assert(!draft.writing);
    if(draft.error){
        assert(draft.view==editing&&draft.folder.empty()&&!draft.text.empty());
    }else{
        assert(draft.view==complete&&draft.text.empty()&&draft.caret==0);
    }
}
static std::string check_report(const std::wstring& dir){
    const auto text=read_bytes(dir+L"\\report.txt");
    assert(text.find(u8"Slot 2\ncaf\u00e9 \u4e2d \U0001f50e")!=std::string::npos);
    assert(text.find("field=123\nfps=60\n")!=std::string::npos);
    for(auto s:{"12345678901234567","game_data","incident_storage.exe","\\Reports",":\\"})
        assert(text.find(s)==std::string::npos);
    return text;
}
int main(){
    // Work only beside this test binary in dist. No real profile, clipboard or AppData.
    wchar_t exe[MAX_PATH]{};
    assert(GetModuleFileNameW(nullptr,exe,MAX_PATH));
    const auto base=std::wstring(exe)+L".fixture-"+std::to_wstring(GetCurrentProcessId());
    const auto profile=base+L"\\12345678901234567",data=profile+L"\\game_data",user=data+L"\\user";
    const auto saves=user+L"\\saves",reports=base+L"\\Reports-\u03bb",slot=saves+L"\\slot2_save02.ff8";
    for(auto& dir:{base,profile,data,user,saves,reports})assert(CreateDirectoryW(dir.c_str(),nullptr));
    const std::string fake("test\0save",9);
    assert(write_new(slot,fake.data(),fake.size()));
    const auto disk=geo::incident_save::latest_in(base);
    assert(disk.name==L"slot2_save02.ff8");
    const std::vector<unsigned char> image={'B','M',0,255};
    const std::string bmp(image.begin(),image.end());
    const auto first=reports+L"\\2026-12-27_14-05-09",second=first+L"-1",third=first+L"-2";

    // A missing image leaves the note editable. Retry with both attachments disabled.
    open_form(disk);
    submit(reports,{});
    assert(draft.error&&missing(first));
    key(VK_UP);key(VK_UP);key(VK_RETURN);
    assert(!draft.include_picture);
    key(VK_DOWN);key(VK_DOWN);
    submit(reports,image);
    assert(!draft.error&&draft.folder==first);
    const auto original=check_report(first);
    assert(original.find("slot2_save02.ff8")==std::string::npos&&original.find("scene.bmp")==std::string::npos);
    assert(missing(first+L"\\scene.bmp")&&missing(first+L"\\"+disk.name));

    // A second report in the same second gets its own directory and both requested files.
    open_form(disk);
    key(VK_DOWN);key(VK_DOWN);key(VK_RETURN);key(VK_DOWN);
    assert(draft.include_save);
    submit(reports,image);
    assert(!draft.error&&draft.folder==second);
    const auto attached=check_report(second);
    assert(attached.find("slot2_save02.ff8")!=std::string::npos&&attached.find("scene.bmp")!=std::string::npos);
    assert(read_bytes(second+L"\\scene.bmp")==bmp&&read_bytes(second+L"\\"+disk.name)==fake);
    assert(read_bytes(slot)==fake);

    // Fail the optional copy after writing the note and image. The retry reuses the cleaned name.
    open_form(disk);
    key(VK_DOWN);key(VK_DOWN);key(VK_RETURN);key(VK_DOWN);
    assert(DeleteFileW(slot.c_str()));
    submit(reports,image);
    assert(draft.error&&missing(third));
    key(VK_UP);key(VK_RETURN);key(VK_DOWN);
    submit(reports,image);
    assert(!draft.error&&draft.folder==third);
    assert(check_report(third).find("slot2_save02.ff8")==std::string::npos);
    assert(read_bytes(third+L"\\scene.bmp")==bmp&&missing(third+L"\\"+disk.name));
    assert(check_report(first)==original&&check_report(second)==attached);
    assert(DeleteFileW((second+L"\\"+disk.name).c_str()));
    for(auto& dir:{second,third})assert(DeleteFileW((dir+L"\\scene.bmp").c_str()));
    for(auto& dir:{first,second,third})assert(DeleteFileW((dir+L"\\report.txt").c_str())&&RemoveDirectoryW(dir.c_str()));
    for(auto& dir:{reports,saves,user,data,profile,base})assert(RemoveDirectoryW(dir.c_str()));
}
