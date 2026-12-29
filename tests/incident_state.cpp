#define GEO_TEST
#include "../src/geometry.cpp"
#include <cassert>

using namespace geo;
namespace bg=geo::texture_dump::bg;
namespace rate=geo::engine_rate;
namespace dialog=rate::field_dialogue;

// Synthetic guest pages. No game, save, graphics context or log required.
static uint32_t pages[0x3000]{};
static std::vector<BYTE> storage(16*4096);
template<class T> static void put(uint32_t address,T value){
    static_assert(sizeof(T)<=4);
    assert(address/4096<std::size(pages)&&(address&4095)+sizeof(T)<=4096);
    uint32_t& page=pages[address/4096];
    if(!page){
        static size_t used=0;
        assert(used+4096<=storage.size());
        page=uint32_t(uintptr_t(storage.data()+used));used+=4096;
    }
    std::memcpy(reinterpret_cast<void*>(page+(address&4095)),&value,sizeof(T));
}
int main(){
    auto report=incident_state::snapshot();
    auto has=[&](const char* text){return report.find(text)!=std::string::npos;};
    assert(has(update_version::tag)&&has("engine=unavailable")&&has("3x=unknown")&&!has("actor="));

    native_pose::guest_page_table=pages;
    native_pose::guest_pages_begin_frame();
    current.mode=1;current.w=1920;current.h=1080;
    current.travel=Frame::Travel::scene;
    display_settings.fps_counter=1;fps_counter::rate=59;
    rate::test=true;rate::lent=true;
    bg::Field room{"bgroom"};
    bg::field=&room;bg::field_now=1;bg::active=true;bg::map_names={"","bgroom","bgroad"};
    put<uint16_t>(engine_layout->field,2);
    put<uint16_t>(field_background::previous_id,1);
    put<uint32_t>(field_background::phase,6);
    put<uint8_t>(field_background::fade,1);
    report=incident_state::snapshot();
    assert(has("Scene field (1)")&&has("1920x1080")&&has("measured=59")&&has("3x=on"));
    assert(has("live=2 (bgroad)")&&has("resident=1 (bgroom)")&&has("previous_field=1 phase=6 fade=1"));
    assert(has("Dialogue unavailable"));

    // The panel disables correction on its opening swap. The report must
    // describe the preceding field frame, including when no shift was drawn.
    state_frame=40;
    field_scroll::observe(current,{-3,2,true});
    retro_panel::open=true;
    ++state_frame;
    field_scroll::observe(current,{});
    report=incident_state::snapshot();
    assert(has("Field camera before panel frame=40 follow=1 correction_px=-3,2"));
    assert(has("sampled=1 corrected=1"));
    retro_panel::open=false;
    ++state_frame;
    field_scroll::observe(current,{});
    report=incident_state::snapshot();
    assert(has("Field camera before panel frame=42 follow=0 correction_px=0,0"));
    ++state_frame;
    field_scroll::observe(current,{0,0,true});
    ++state_frame;
    current.layout_override=6;
    report=incident_state::snapshot();
    assert(!has("Field camera before panel"));
    field_scroll::observe(current,{});
    current.layout_override=-1;
    report=incident_state::snapshot();
    assert(!has("Field camera before panel")&&has("sampled=2 corrected=1"));

    constexpr uint32_t state=0x10000,list=0x11000;
    put(dialog::state_ptr,state);put<uint8_t>(state+0xd2,2);
    put<uint8_t>(state+0xd3,3);put<uint8_t>(state+0xd4,1);
    put<uint8_t>(dialog::windows+0x28,1);put<uint8_t>(dialog::windows+0x29,0xff);
    put<uint32_t>(dialog::windows+8,0xabcdef12); // message pointer must stay private
    put(rate::others,list);put<uint8_t>(rate::other_count,10);put<uint16_t>(rate::player_index,9);
    put<uint8_t>(list+0x256,7);
    constexpr uint32_t player=list+9*0x264;
    put<uint8_t>(player+0x256,4);put<int32_t>(player+0x190,-4096);
    put<int16_t>(player+0x1fe,23);put<uint16_t>(player+0x206,32);
    put<int16_t>(player+0x208,-1);put<uint16_t>(player+0x20a,16);
    put<uint16_t>(player+0x20c,64);put<uint32_t>(player+0x160,0x2000);
    constexpr uint32_t model=0x15000;
    put<uint32_t>(rate::models+4*4,model);put<uint32_t>(model+8,0x12345678);
    put<uint16_t>(model+0xc,192);put<uint16_t>(model+0x52,80);
    auto& pending=rate::steps[9];
    assert(pending.owner.read_actor(player,2));
    pending.full=-3;pending.written=-1;rate::steps_halved=true;
    auto before=storage;
    report=incident_state::snapshot();
    assert(storage==before&&report.size()<4096&&!has("abcdef12")&&!has("2882400018"));
    assert(has("window=0 ready=1 choice=0 locked=0 sync=1")&&has("window=1 ready=0 choice=1 locked=1 sync=0"));
    assert(has("actor=9 player model=4 xyz=-1.00")&&has("speed=23 cursor=32 step=-1 range=[16,64) loop=1"));
    assert(has("actor=6 ")&&!has("actor=7 "));
    assert(has("model_cursor=80 clip_length=192 full_step=-3 split=1")&&!has("305419896"));
    ++pending.owner.field_id;
    report=incident_state::snapshot();
    assert(has("full_step=-1 split=0")&&storage==before);
    rate::steps_halved=false;

    std::memcpy(room.name,"ABCDEFGHIJKL",12);
    current.mode=0;current.layout_override=1;current.travel=Frame::Travel::fade;
    report=incident_state::snapshot();
    assert(has("ABCDEFGHIJKL)")&&has("travel=fade")&&has("live=2")&&!has("window=")&&!has("actor="));
    current.mode=1;current.layout_override=-1;current.opening=Frame::Opening::save_menu;
    current.menu_half_width=290;
    report=incident_state::snapshot();
    assert(has("opening=save")&&has("half_width=290")&&!has("Field live")&&!has("window=")&&!has("actor="));
    current.opening=Frame::Opening::none;current.mode=6;
    report=incident_state::snapshot();
    assert(has("Scene menu")&&!has("Field live")&&!has("window=")&&!has("actor="));
    current.mode=2;rate::vehicle_id=20;rate::train_ride=true;rate::world_stage=2;
    rate::train::enabled=true;rate::train::cars.route=4;rate::train::blends=16;
    world_cost.finish(WorldFrameCost::full,1,1);
    world_cost.finish(WorldFrameCost::full,1.0101,1.0167);
    report=incident_state::snapshot();
    assert(has("world timing 60 | 1 ticks")&&has("p95 <=10.25")&&world_cost.windows[WorldFrameCost::full].count==1);
    assert(has("World vehicle=20 train_interpolation=1 rail=4 blends=16 cuts=0")&&has("world_stage=2")&&!has("actor="));
    rate::world_pacing.reduced=true;
    report=incident_state::snapshot();
    assert(has("adaptive_30=1")&&has("world_stage=0")&&has("train_interpolation=0"));
    rate::world_pacing={};
    rate::train_ride=rate::train::enabled=false;
    current.mode=1;engine_layout=&engine_layouts[1];
    put<uint16_t>(engine_layout->field,1);
    report=incident_state::snapshot();
    assert(has("engine=Japanese")&&has("live=1 (bgroom)")&&!has("Dialogue")&&!has("actor="));
    engine_layout=&engine_layouts[0];
    put<uint32_t>(rate::others,UINT32_MAX-100);put<uint32_t>(dialog::state_ptr,UINT32_MAX-100);
    bg::map_names[2]="a\nBAD";room.name[2]='\n';
    report=incident_state::snapshot();
    assert(has("live=2 (?)")&&has("resident=1 (?)")&&has("Dialogue unavailable")&&!has("BAD")&&!has("actor="));
    std::puts("Incident diagnostics verified for unavailable engine, field, fade, save, menu and Japanese edition");
}
