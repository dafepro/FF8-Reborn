#pragma once
// Take the snapshot on the drawing thread. Only the finished text may leave
// that thread. Do not collect input, message text, save contents or addresses.
namespace incident_state {
namespace bg=texture_dump::bg;
static const char* scene(int mode){
    switch(mode){
    case 0:return "transition";
    case 1:return "field";
    case 2:return "world";
    case 3:return "battle";
    case after_battle_mode:return "results";
    case 6:return "menu";
    case card_transition::mode:return "Triple Triad";
    case encounter_transition:return "encounter";
    default:return "unknown";
    }
}
template<class... Args> static void line(std::string& out,const char* format,Args... args){
    char buffer[384]{};
    std::snprintf(buffer,sizeof(buffer),format,args...);
    out+=buffer;out+='\n';
}
// The pack uses 12-byte room codes, not necessarily NUL-terminated strings.
static std::string room(const char* code){
    std::string name;
    if(code)for(size_t i=0;i<sizeof(bg::Field::name)&&code[i];++i){
        char c=code[i];
        if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-'))return "?";
        name+=c;
    }
    return name.empty()?"?":name;
}
#ifdef GEO_NATIVE_CAPTURE
template<class T> static bool read(uint32_t address,T& value){
    return native_pose::fetch(address,&value,sizeof(value));
}
static void dialogue(std::string& out){
    namespace dialog=engine_rate::field_dialogue;
    uint32_t state=0;
    uint8_t masks[3]{};
    if(!read(dialog::state_ptr,state)||!state||state>UINT32_MAX-0xd4||!read(state+0xd2,masks)){
        out+="Dialogue unavailable\n";return;
    }
    line(out,"Dialogue active_mask=%u polled=%d pending_confirm=%d",unsigned(masks[1]),
         dialog::polled.state!=0,dialog::pending.state!=0);
    for(unsigned i=0;i<8;++i){
        const unsigned bit=1u<<i;
        if(!(masks[1]&bit))continue;
        uint8_t flags[2]{};
        if(!read(dialog::windows+dialog::stride*i+0x28,flags))continue;
        line(out,"  window=%u ready=%d choice=%d locked=%d sync=%d",i,
             flags[0]==1,flags[1]!=0xff,bool(masks[0]&bit),bool(masks[2]&bit));
    }
}
static void actors(std::string& out){
    uint32_t list=0;
    const unsigned count=engine_rate::entity_count(list);
    if(!count||uint64_t(list)+count*0x264u>0x100000000ULL)return;
    uint16_t player=0xffff;
    read(engine_rate::player_index,player);
    uint16_t field=0;
    const bool known_field=read(engine_layout->field,field);
    unsigned shown=0;
    // Prefer the player even when their index falls outside the first eight.
    for(unsigned n=0;n<=count&&shown<8;++n){
        const unsigned i=n?n-1:player;
        if(i>=count||(n&&i==player))continue;
        const uint32_t actor=list+i*0x264;
        uint8_t slot=0;
        int32_t pos[3]{};
        int16_t speed=0;
        struct {uint16_t cursor;int16_t step;uint16_t first,end;} anim{};
        uint32_t flags=0;
        if(!read(actor+0x256,slot)||slot>=32||!read(actor+0x190,pos)||!read(actor+0x1fe,speed)||
           !read(actor+0x206,anim)||!read(actor+0x160,flags))continue;
        if(!shown++)out+="Field actors (animation in sixteenths of a frame)\n";
        line(out,"  actor=%u%s model=%u xyz=%.2f,%.2f,%.2f speed=%d cursor=%d step=%d range=[%d,%d) loop=%d",
             i,i==player?" player":"",unsigned(slot),pos[0]/4096.,pos[1]/4096.,pos[2]/4096.,speed,
             anim.cursor,anim.step,anim.first,anim.end,bool(flags&0x2000));
        // Locomotion advances the model independently of the script cursor.
        // Distinguish the actor's native rate from a temporary 60 Hz half.
        engine_rate::ActorClip clip{};
        uint16_t cursor;
        if(known_field&&clip.read_actor(actor,field)&&clip.read_clip()&&read(clip.model+0x52,cursor)){
            const auto& pending=engine_rate::steps[i];
            const bool split=engine_rate::steps_halved&&pending.full&&pending.written==anim.step&&
                             clip.same_actor(pending.owner);
            line(out,"    model_cursor=%d clip_length=%d full_step=%d split=%d",
                 cursor,clip.length,split?pending.full:anim.step,split);
        }
    }
}
#endif
static std::string snapshot(){
    std::string out;
    const auto& s=display_settings;
    const Frame& f=current;
    bool available=engine!=nullptr;
#ifdef GEO_NATIVE_CAPTURE
    available=available||native_pose::guest_page_table;
#endif
    const int mode=engine?game_mode():f.mode;
    line(out,"Quick Triad %s %s engine=%s frame=%u",update_version::tag,update_version::channel,
         available?engine_layout->label:"unavailable",state_frame);
    line(out,"Scene %s (%d) rendered=%d previous=%d layout=%d travel=%s opening=%s movie=%d",
         scene(mode),mode,f.mode,previous.mode,f.layout(),
         f.travel==Frame::Travel::fade?"fade":f.travel==Frame::Travel::scene?"scene":"none",
         f.opening==Frame::Opening::save_menu?"save":f.opening==Frame::Opening::none?"none":"title",f.field_movie);
    RECT box{};
    const bool client=dc&&GetClientRect(WindowFromDC(dc),&box);
    line(out,"Screen %dx%d wide=%d wide_active=%d wide_menus=%d wide_battle_menus=%d field_sides=%d filter=%d blur=%d",
         client?int(box.right):f.w,client?int(box.bottom):f.h,s.wide,wide_picture(),s.wide_menus,s.wide_battle_menus,
         s.field_sides,s.retro.mode,s.retro.motion_blur);
    line(out,"Layout rows=%d menu_edge=%d top=%d bottom=%d half_width=%d Reborn_scale=%d%%",
         f.raster_rows,f.menu_edge,f.menu_top,f.menu_bottom,f.menu_half_width,s.menu_scale);
    if(f.valid&&in_game_menu(f)&&wide_picture()&&s.wide_menus){
        const WideView view(f,true);
        line(out,"Menu stretch=%.4f joined_tiles=%u marked_rows=%u",
             view.menu_stretch,view.joined_tiles,view.marked_rows);
    }
    line(out,"HD installed=%d textures=%d backgrounds=%d active=%d resident=%d (%s) large_canvases=%d",
         hd_pack_installed.load(),s.hd_textures,s.hd_backgrounds,bg::active,bg::field_now,
         room(bg::field?bg::field->name:nullptr).c_str(),bg::canvases_large);
    const auto& models=hd_field_models::totals;
    line(out,"Field HD models=%d draws=%u refined=%u skipped=%u capped=%u",
         s.hd_models,models.recognized,models.refined,models.skipped,models.capped);
    line(out,"QoL QuickRewards=%d ReuseHand=%d QuickRematch=%d CardTarget=%d Draw100=%d GFAP=%d",
         s.quick_rewards,s.reuse_hand,s.quick_rematch,s.card_target,s.draw_100,s.ap_multiplier);
    line(out,"FPS setting=%s measured=%s",s.fps_setting?std::to_string(s.fps_setting).c_str():"original",
         s.fps_counter&&fps_counter::rate>=0?std::to_string(fps_counter::rate).c_str():"unavailable");
#ifdef GEO_NATIVE_CAPTURE
    namespace rate=engine_rate;
    line(out,"Field HD animations=%d transitions=%u ticks_blended=%u",s.hd_animations,
         rate::hd_locomotion::transitions,rate::hd_locomotion::samples);
    const auto& motion=rate::hd_locomotion::history;
    if(mode==1&&s.hd_animations&&motion.prior.model)
        line(out,"Field pose clip=%u cursor=%u blend_tick=%u blocked=%u",
             unsigned(motion.prior.clip),unsigned(motion.prior.cursor),motion.age,motion.stride.blocked);
    line(out,"Field camera hook=%d sampled=%u corrected=%u",
         rate::field_camera::installed,field_scroll::sampled,field_scroll::corrected);
    const auto& camera=field_scroll::last_field;
    if(mode==1&&f.mode==1&&f.layout()==1&&camera.frame)
        line(out,"Field camera before panel frame=%u follow=%d correction_px=%d,%d",
             camera.frame,camera.shift.follow,camera.shift.x,camera.shift.y);
    line(out,"Field stride contact_hook=%d paused_ticks=%u resumes=%u",
         rate::field_contact::installed,rate::hd_locomotion::pauses,rate::hd_locomotion::resumes);
    line(out,"Field turns blended=%u analog_hook=%d reads=%u matched=%u intermediate=%u",
         rate::field_turn_pose::blends,rate::field_steering::installed,rate::field_steering::reads,
         rate::field_steering::aligned,rate::field_steering::intermediate);
    line(out,"Engine hooks=%d 3x=%s field_stage=%d world_stage=%d battle_stage=%d field_tick=%d odd=%d",
         rate::test,!rate::test||rate::fixed?"unknown":rate::lent?"on":"off",
         rate::stage,rate::world_stage_now(),rate::battle_stage,rate::field,rate::odd);
    if(mode==2)line(out,"World vehicle=%d train_interpolation=%d rail=%u blends=%u cuts=%u adaptive_30=%d",
        int(rate::vehicle_id),rate::train::enabled&&!rate::world_pacing.reduced,unsigned(rate::train::cars.route),
        rate::train::blends,rate::train::cuts,rate::world_pacing.reduced);
    if(mode==2)world_cost.describe([&](const char* timing){out+=timing;});
    if(!available||(mode!=1&&!(mode==0&&f.layout()==1))||f.field_movie||f.opening!=Frame::Opening::none)return out;
    uint16_t live=0,from=0;
    uint32_t phase=0;
    uint8_t fade=0;
    if(read(engine_layout->field,live))
        line(out,"Field live=%d (%s)",live,room(live<bg::map_names.size()?bg::map_names[live].c_str():nullptr).c_str());
    if(read(field_background::previous_id,from)&&read(field_background::phase,phase)&&read(field_background::fade,fade))
        line(out,"Transition previous_field=%d phase=%u fade=%d",from,unsigned(phase),fade);
    // The dialogue masks and animation ranges are verified only on EFIGS.
    if(rate::efigs()&&mode==1&&f.layout()==1){
        dialogue(out);
        actors(out);
    }
#endif
    return out;
}
}
