#pragma once
// Included inside engine_rate. Camera tracking also uses the 60 Hz field
// clock but works independently of the optional animation and input changes.
namespace field_motion {
static bool can_sample(){
    return active()&&stage==3&&efigs()&&!retro_panel::is_open()&&!quick_rematch::capturing();
}
// A fixed diagnostic stage bypasses the normal 3x limiter handoff.
static bool animations_enabled(){return display_settings.hd_animations&&!fixed&&can_sample();}
// EFIGS 28E6D0..28E74F initializes the player's three clip selectors,
// normally 0, 1 and 2. Some fields or characters use different IDs.
enum class Clip : uint8_t { unknown, idle, walk, run, other };
static Clip classify(uint32_t actor,const BYTE* header){
    if(!efigs()||!actor||actor>UINT32_MAX-0x251||!header)return Clip::unknown;
    // 28F14C compares the 16-bit current clip ID with the requested byte.
    // 885205..885217 stores that ID at model+0x7E.
    uint16_t id;
    memcpy(&id,header+0x7e,sizeof(id));
    BYTE ids[3];
    if(id>255||!quick_rematch::read(actor+0x24f,ids)||
       ids[0]==ids[1]||ids[0]==ids[2]||ids[1]==ids[2])return Clip::unknown;
    // Both neutral input and a rejected move request idle (2916AD,
    // 291F34). A successful move selects walk (292214) or run (292168).
    if(id==ids[0])return Clip::idle;
    if(id==ids[1])return Clip::walk;
    if(id==ids[2])return Clip::run;
    return Clip::other;
}
}
