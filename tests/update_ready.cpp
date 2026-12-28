#define GEO_TEST
#ifndef GEO_NATIVE_CAPTURE
#define GEO_NATIVE_CAPTURE
#endif
#include "../src/geometry.cpp"

using namespace geo;
using namespace geo::retro_panel;

static void fork_feed(){
    const std::string hash(64,'a');
    for(const char* channel:{"windows","deck"}){
        const std::string prefix=std::string("FF8-Quick-Triad-feed-1\n")+channel+"\n";
        auto feed=[&](unsigned build,const std::string& tag){
            return prefix+std::to_string(build)+"\n"+tag+"\n"+hash+"\n";
        };
        update_feed::Release release;
        demand(update_feed::parse(feed(update_version::build,update_version::tag),channel,release)&&
               release.build==update_version::build&&release.tag==update_version::tag&&release.sha256==hash,
               "current fork build and tag agree");
        demand(update_feed::parse(feed(1070602,"v1.7.6-qt.2"),channel,release)&&release.build==1070602,
               "next fork revision");
        demand(update_feed::parse(feed(1070701,"v1.7.7-qt.1"),channel,release)&&release.build==1070701,
               "next merged upstream release");
        for(const char* bad:{"v1.7.6","v1.7.6-deck.1","v1.7.6-qt.0","v1.7.6-qt.01","v1.7.6-qt.100",
                             "v1.7.6-qt.2","v1.7.7-qt.1","v1.7.6-qt.1/extra","v1.7.6-qt.-1"})
            demand(!update_feed::parse(feed(1070601,bad),channel,release),"reject malformed tag or wrong build");
        const auto valid=feed(1070601,"v1.7.6-qt.1");
        demand(!update_feed::parse(valid,channel[0]=='d'?"windows":"deck",release),"cross-platform feed");
        demand(!update_feed::parse(std::string("FF8-Reborn-feed-1\n")+channel+"\n1070600\nv1.7.6\n"+hash+"\n",
                                   channel,release),"reject stock feed");
        demand(!update_feed::parse(valid+"extra\n",channel,release)&&
               !update_feed::parse(valid.substr(0,valid.size()-2)+"Z\n",channel,release),"strict feed format");
    }
}

// Put the receipt and staged DLL next to an isolated module from this test.
// Loading it as an inert image supplies a real HMODULE without running any code.
struct UpdateFixture {
    std::wstring folder,module_file;
    HMODULE module=nullptr;
    std::vector<unsigned char> payload;
    unsigned build=update_version::build+1;

    UpdateFixture(){
        wchar_t temp[MAX_PATH],name[MAX_PATH],system[MAX_PATH];
        demand(GetTempPathW(MAX_PATH,temp)&&GetTempFileNameW(temp,L"f8r",0,name),"test directory name");
        demand(DeleteFileW(name)&&CreateDirectoryW(name,nullptr),"isolated update directory");
        folder=name;module_file=folder+L"\\renderer-fixture.dll";
        demand(GetSystemDirectoryW(system,MAX_PATH)>0,"system directory");
        const auto source=std::wstring(system)+L"\\version.dll";
        demand(CopyFileW(source.c_str(),module_file.c_str(),TRUE),"copy inert test module");
        module=LoadLibraryExW(module_file.c_str(),nullptr,DONT_RESOLVE_DLL_REFERENCES);
        demand(module!=nullptr,"map inert isolated module");
        update_slots::Handle file(update_slots::open_read(module_file));
        demand(file.valid(),"test image");
        payload.resize(update_slots::file_size(file.value));DWORD read=0;
        demand(ReadFile(file.value,payload.data(),DWORD(payload.size()),&read,nullptr)&&read==payload.size(),"read fixture");
        const update_slots::Identity id={"FF8-Quick-Triad-v1",build,update_slots::platform_id(update_version::channel)};
        const auto* bytes=reinterpret_cast<const unsigned char*>(&id);
        payload.insert(payload.end(),bytes,bytes+sizeof(id));
    }
    ~UpdateFixture(){
        update_slots::Paths paths(module);
        FreeLibrary(module);
        DeleteFileW(paths.slot(0).c_str());DeleteFileW(paths.slot(1).c_str());
        DeleteFileW(paths.receipt().c_str());DeleteFileW(module_file.c_str());RemoveDirectoryW(folder.c_str());
    }
};

static void rejected_updates(){
    UpdateFixture fixture;
    const auto channel=update_version::channel;
    const auto current=update_version::build;
    update_slots::Paths paths(fixture.module);
    auto reject=[&](const update_slots::Identity& identity,unsigned build,const char* reason){
        auto bytes=fixture.payload;
        std::memcpy(bytes.data()+bytes.size()-sizeof(identity),&identity,sizeof(identity));
        const auto sum=update_slots::sha256(bytes.data(),bytes.size());
        bool refused=false;
        try{refused=!update_slots::stage(fixture.module,channel,current,build,sum,bytes);}
        catch(const std::runtime_error&){refused=true;}
        demand(refused&&GetFileAttributesW(paths.receipt().c_str())==INVALID_FILE_ATTRIBUTES,reason);

        // Model a stock updater that already wrote a file and its correct checksum.
        update_slots::Receipt record;record.build=build;record.hashes[0]=sum;
        const auto text=record.encode(channel);
        update_slots::write_atomic(paths.slot(0),bytes.data(),DWORD(bytes.size()),true);
        update_slots::write_atomic(paths.receipt(),text.data(),DWORD(text.size()),true);
        demand(!update_slots::pending(fixture.module,channel,current),reason);
        demand(DeleteFileW(paths.receipt().c_str())&&DeleteFileW(paths.slot(0).c_str()),"clear rejected fixture");
    };
    const auto platform=update_slots::platform_id(channel);
    reject({"FF8-Reborn-Renderer-v1",fixture.build,platform},fixture.build,"reject stock DLL with matching hash");
    reject({"FF8-Quick-Triad-v1",fixture.build,3u-platform},fixture.build,"reject wrong platform DLL");
    reject({"FF8-Quick-Triad-v1",current,platform},fixture.build,"reject mislabelled build");
    reject({"FF8-Quick-Triad-v1",current,platform},current,"reject equal build");
    reject({"FF8-Quick-Triad-v1",current-1,platform},current-1,"reject downgrade");
}

int main() try{
    fork_feed();
    rejected_updates();
    puts("Quick Triad feeds, build ordering, platform and renderer checks passed");
    UpdateFixture test;
    const auto channel=update_version::channel;
    const auto current=update_version::build;
    const auto sum=update_slots::sha256(test.payload.data(),test.payload.size());
    demand(update_slots::stage(test.module,channel,current,test.build,sum,test.payload),"stage a verified update");
    demand(update_slots::pending(test.module,channel,current),"verify receipt before offline check");
    mod_update::setup(test.module);
    // Run just the existing-receipt branch. No network request is necessary.
    mod_update::say(update_checking,L"");mod_update::work(nullptr);
    demand(update_status()==update_ready,"a prior verified receipt is recognized");
    mod_update::on_first_present();demand(!open&&!update_choice_open,"no auto dialog during gameplay");

    const HWND window=CreateWindowW(L"STATIC",L"FF8 Reborn test window",WS_POPUP,0,0,100,100,nullptr,nullptr,nullptr,nullptr);
    demand(window!=nullptr,"test window");
    attached=window;
    auto queued=[&](){MSG message{};return PeekMessageW(&message,window,WM_CLOSE,WM_CLOSE,PM_REMOVE)!=0;};
    demand(!mod_update::close_for_update()&&!queued(),"unattached window rejected");
    demand(SetWindowSubclass(window,window_proc,1,0),"attach test panel");
    retro_panel::current=&display_settings.retro;
    RetroSettings settings=RetroSettings::recommended();
    open=true;page=Section::Display;row=ModUpdate;dirty=true;
    mod_update::on_first_present();demand(!update_choice_open,"leave an active edit alone");
    dirty=false;mod_update::on_first_present();
    demand(update_choice_open&&!close_update_now&&!queued(),"verified completion prompts with Later selected");
    handle_key(VK_RETURN,nullptr,settings);
    mod_update::on_first_present();
    demand(!update_choice_open&&open&&!queued()&&update_slots::pending(test.module,channel,current),"Later keeps the verified update");
    handle_key(VK_RETURN,nullptr,settings);
    demand(update_choice_open,"ready row can reopen the choice");
    handle_key(VK_UP,nullptr,settings);handle_key(VK_RETURN,nullptr,settings);
    // Remove the message without dispatching it. This is always a private test window.
    demand(!open&&queued()&&!queued()&&IsWindow(window),"one standard close request for the game window");
    demand(update_slots::pending(test.module,channel,current),"next launch can still see the receipt");

    update_slots::Paths paths(test.module);
    test.payload.back()^=1;
    update_slots::write_atomic(paths.slot(0),test.payload.data(),DWORD(test.payload.size()),true);
    demand(!mod_update::close_for_update()&&!queued()&&update_status()==update_error,"altered payload prevents closing");
    DestroyWindow(window);
    puts("Verified staging: Later, deferred prompt, manual reopen, single window close, next-launch receipt and tamper handling passed");
    return 0;
}catch(const std::exception& e){
    fprintf(stderr,"Update-ready test: %s\n",e.what());return 1;
}
