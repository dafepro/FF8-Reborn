#pragma once

namespace incident_save {
// Discovery only reads metadata. Never hold a save open while the report form is up.
struct Save {
    std::wstring name,folder;
    BY_HANDLE_FILE_INFORMATION file{};
    FILE_BASIC_INFO times{};
};
static bool directory(const std::wstring& path){
    const DWORD a=GetFileAttributesW(path.c_str());
    return a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY)&&!(a&FILE_ATTRIBUTE_REPARSE_POINT);
}
static bool normal_name(const std::wstring& s){
    return s.size()==16&&s.compare(0,4,L"slot")==0&&(s[4]=='1'||s[4]=='2')&&s.compare(5,5,L"_save")==0&&
           s[10]>='0'&&s[10]<='9'&&s[11]>='0'&&s[11]<='9'&&s.compare(12,4,L".ff8")==0;
}
static bool describe(HANDLE h,Save& s){
    return GetFileInformationByHandle(h,&s.file)&&GetFileInformationByHandleEx(h,FileBasicInfo,&s.times,sizeof(s.times))&&
           !(s.file.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE))&&
           s.file.nNumberOfLinks==1&&!s.file.nFileSizeHigh&&s.file.nFileSizeLow&&s.file.nFileSizeLow<=1024*1024;
}
static Save latest_in(const std::wstring& steam){
    if(!directory(steam))return {};
    WIN32_FIND_DATAW d{};
    HANDLE it=FindFirstFileW((steam+L"\\*").c_str(),&d);
    if(it==INVALID_HANDLE_VALUE)return {};
    std::wstring folder;
    do{
        std::wstring id=d.cFileName;
        if(!(d.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)||id.find_first_not_of(L"0123456789")!=std::wstring::npos)continue;
        // We cannot tell which of several Steam accounts is playing.
        if(!folder.empty()){FindClose(it);return {};}
        folder=steam+L"\\"+id;
    }while(FindNextFileW(it,&d));
    const bool scanned=GetLastError()==ERROR_NO_MORE_FILES;
    FindClose(it);
    if(!scanned||folder.empty()||!directory(folder))return {};
    for(const auto part:{L"\\game_data",L"\\user",L"\\saves"})if(!directory(folder+=part))return {};
    it=FindFirstFileW((folder+L"\\slot*.ff8").c_str(),&d);
    if(it==INVALID_HANDLE_VALUE)return {};
    Save s;
    do{
        if(!normal_name(d.cFileName))continue;
        if(s.name.empty()||CompareFileTime(&d.ftLastWriteTime,&s.file.ftLastWriteTime)>0){
            s.name=d.cFileName;
            s.file.ftLastWriteTime=d.ftLastWriteTime;
        }
    }while(FindNextFileW(it,&d));
    const bool complete=GetLastError()==ERROR_NO_MORE_FILES;
    FindClose(it);
    if(!complete||s.name.empty())return {};
    s.folder=folder;
    HANDLE h=CreateFileW((folder+L"\\"+s.name).c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ,nullptr,
                         OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(h==INVALID_HANDLE_VALUE)return {};
    const bool ok=describe(h,s);
    CloseHandle(h);
    return ok?s:Save{};
}
static Save latest(){
    wchar_t docs[MAX_PATH]{};
    if(SHGetFolderPathW(nullptr,CSIDL_PERSONAL,nullptr,SHGFP_TYPE_CURRENT,docs)!=S_OK)return {};
    return latest_in(std::wstring(docs)+L"\\My Games\\FINAL FANTASY VIII Remastered\\Steam");
}
static std::string label(const Save& s){
    if(!normal_name(s.name))return "No disk save available";
    std::string name(s.name.begin(),s.name.end());
    SYSTEMTIME utc{},local{};
    if(!FileTimeToSystemTime(&s.file.ftLastWriteTime,&utc)||!SystemTimeToTzSpecificLocalTime(nullptr,&utc,&local))return name;
    char stamp[40];
    std::snprintf(stamp,sizeof(stamp)," (%04u-%02u-%02u %02u:%02u)",local.wYear,local.wMonth,local.wDay,local.wHour,local.wMinute);
    return name+stamp;
}
static bool copy(const Save& s,const std::wstring& report){
    if(!normal_name(s.name)||!directory(report)||!directory(s.folder))return false;
    HANDLE h=CreateFileW((s.folder+L"\\"+s.name).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,
                         OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    // Refuse replacement, overwrite or a concurrent writer. Copy only the unnamed stream.
    Save now;
    bool ok=describe(h,now)&&now.file.dwVolumeSerialNumber==s.file.dwVolumeSerialNumber&&
            now.file.nFileIndexHigh==s.file.nFileIndexHigh&&now.file.nFileIndexLow==s.file.nFileIndexLow&&
            now.file.nFileSizeLow==s.file.nFileSizeLow&&now.times.ChangeTime.QuadPart==s.times.ChangeTime.QuadPart&&
            now.times.LastWriteTime.QuadPart==s.times.LastWriteTime.QuadPart;
    std::vector<char> bytes(ok?s.file.nFileSizeLow:0);
    DWORD count=0;
    ok=ok&&ReadFile(h,bytes.data(),DWORD(bytes.size()),&count,nullptr)&&count==bytes.size();
    CloseHandle(h);
    if(!ok)return false;
    const auto path=report+L"\\"+s.name;
    h=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    ok=WriteFile(h,bytes.data(),DWORD(bytes.size()),&count,nullptr)&&count==bytes.size();
    if(!CloseHandle(h)||!ok){DeleteFileW(path.c_str());return false;}
    return true;
}
}
