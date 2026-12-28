#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <string>
#include <vector>
#include <cstdio>
#include <cassert>
namespace geo {
#include "../src/incident_save.h"
}

// Synthetic profiles beside the test executable. Never query the player's Documents.
using namespace geo::incident_save;
static void fixture(const std::wstring& path,const char* text,DWORD day){
    HANDLE h=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    assert(h!=INVALID_HANDLE_VALUE);
    DWORD n=0;
    assert(WriteFile(h,text,4,&n,nullptr)&&n==4);
    SYSTEMTIME utc{2025,1,0,WORD(day),12,0,0,0};
    FILETIME modified{};
    assert(SystemTimeToFileTime(&utc,&modified)&&SetFileTime(h,nullptr,nullptr,&modified));
    assert(CloseHandle(h));
}
static void verify(const std::wstring& path,const char* text){
    HANDLE h=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    char bytes[5]{};
    DWORD n=0;
    assert(h!=INVALID_HANDLE_VALUE&&ReadFile(h,bytes,sizeof(bytes),&n,nullptr));
    assert(n==4&&std::string(bytes,n)==text);
    assert(CloseHandle(h));
}
int main(){
    wchar_t exe[MAX_PATH]{};
    assert(GetModuleFileNameW(nullptr,exe,MAX_PATH));
    const auto root=std::wstring(exe)+L".fixture-"+std::to_wstring(GetCurrentProcessId());
    const auto profile=root+L"\\12345678901234567",other=root+L"\\12345678901234568",report=root+L"\\report";
    const auto data=profile+L"\\game_data",user=data+L"\\user",saves=user+L"\\saves";
    for(auto& dir:{root,profile,data,user,saves,report})assert(CreateDirectoryW(dir.c_str(),nullptr));
    const auto old=saves+L"\\slot1_save01.ff8",recent=saves+L"\\slot2_save02.ff8",bad=saves+L"\\slot2_saveX9.ff8";
    const auto dest=report+L"\\slot2_save02.ff8";
    fixture(bad,"skip",12);
    assert(latest_in(root).name.empty()&&!copy(Save{},report));
    fixture(old,"old!",6);
    fixture(recent,"good",9);
    const Save s=latest_in(root);
    assert(s.name==L"slot2_save02.ff8"&&label(s).find("slot2_save02.ff8 (2025-01-")==0);
    assert(label(s).find("12345678901234567")==std::string::npos);
    assert(CreateDirectoryW(other.c_str(),nullptr)&&latest_in(root).name.empty()&&RemoveDirectoryW(other.c_str()));
    HANDLE writer=CreateFileW(recent.c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    assert(writer!=INVALID_HANDLE_VALUE&&!copy(s,report)&&CloseHandle(writer));
    assert(copy(s,report)&&!copy(s,report));
    verify(dest,"good");
    verify(recent,"good");
    assert(DeleteFileW(dest.c_str()));
    fixture(recent,"edit",10);
    assert(!copy(s,report));
    assert(DeleteFileW(recent.c_str()));
    fixture(recent,"swap",9); // Same slot, size and displayed timestamp.
    assert(!copy(s,report)&&GetFileAttributesW(dest.c_str())==INVALID_FILE_ATTRIBUTES);
    verify(recent,"swap");
    verify(old,"old!");
    for(auto& file:{bad,recent,old})assert(DeleteFileW(file.c_str()));
    for(auto& dir:{report,saves,user,data,profile,root})assert(RemoveDirectoryW(dir.c_str()));
}
