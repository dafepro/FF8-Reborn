#define GEO_TEST
#undef NDEBUG
#include "../src/geometry.cpp"
#include <cassert>

namespace battle=geo::engine_rate::battle;
namespace mem=geo::native_pose;

// Synthetic ordering table and primitive pool. A node stores its successor
// partly in the primitive tag and partly in its own byte at offset 0x16.
static uint32_t pages[0x3000]{};
static std::vector<BYTE> storage(256*4096);
static unsigned used_pages=0;
static constexpr uint32_t list=0x4000,terminal=0xffffffffu;
static uint32_t slot(unsigned i){return uint32_t(battle::pool_base)+24*i;}
static uint32_t prim(unsigned i){return 0x100000+16*i;}
template<class T> static T& cell(uint32_t address){
    assert(address/4096<std::size(pages)&&(address&4095)+sizeof(T)<=4096);
    auto& p=pages[address/4096];
    if(!p){
        assert((used_pages+1)*4096<=storage.size());
        p=uint32_t(uintptr_t(storage.data()+4096*used_pages++));
    }
    return *reinterpret_cast<T*>(p+(address&4095));
}
static void link_node(unsigned i,uint32_t next){
    cell<uint32_t>(slot(i))=prim(i);
    cell<uint32_t>(prim(i))=0x7a000000u|(next&0xffffff);
    cell<BYTE>(slot(i)+0x16)=BYTE(next>>24);
}
static void chain(unsigned count){
    cell<uint32_t>(list)=slot(0);
    for(unsigned i=0;i<count;++i)link_node(i,i+1<count?slot(i+1):terminal);
}
static void check_edition(){
    mem::guest_pages_begin_frame();
    constexpr unsigned dense=9615;
    cell<uint32_t>(battle::pool_at)=slot(dense);
    const battle::Ranges ranges{{prim(4),prim(dense)}};
    uint32_t late=0;
    auto plan=[&](uint32_t& top){
        return battle::plan_redraw(list,ranges,prim(6),prim(12),top,late);
    };
    chain(7679); // Two original allocations plus 1024 spare nodes fit.
    uint32_t top=slot(7679);
    assert(plan(top)&&top==slot(7679)&&late==prim(11));
    for(uint32_t bad:{slot(0)-24,slot(5)+4,slot(16384),slot(16384)+24})assert(!plan(bad));

    // Dollet X-ATM092. Keep the first four allocations. The two halves
    // of the surviving list must still join after the other 9611 go away.
    chain(dense);
    link_node(1,slot(4));link_node(dense-1,slot(2));link_node(3,terminal);
    top=slot(dense);
    const auto before=storage;
    assert(plan(top)&&top==slot(4)&&late==prim(11));
    assert(storage==before); // Planning must leave the native draw untouched.
    // Simulate a guest mapping that permits reads but cannot be updated.
    for(uint32_t where:{list,prim(1),slot(1)+0x16,uint32_t(battle::pool_at)}){
        assert(mem::writable_guest(where,1));
        auto& mapping=mem::guest_page_cache[(where>>12)&1023];
        mapping.writable=false;
        top=slot(dense);
        assert(!plan(top)&&top==slot(dense)&&storage==before);
        mem::guest_pages_begin_frame();
    }
    assert(battle::unlink(list,ranges)==dense-4);
    assert(battle::rd32(list)==slot(0));
    for(unsigned i=0;i<4;++i){
        const auto tag=battle::rd32(prim(i));
        assert(battle::rd32(slot(i))==prim(i)&&(tag>>24)==0x7a);
        const uint32_t next=(uint32_t(cell<BYTE>(slot(i)+0x16))<<24)|(tag&0xffffff);
        assert(next==(i<3?slot(i+1):terminal));
    }
    // A second phase uses new primitives in the recycled slots.
    link_node(1,slot(4));link_node(4,slot(5));link_node(5,slot(2));
    assert(battle::unlink(list,ranges)==2);
    assert((battle::rd32(prim(1))&0xffffff)==(slot(2)&0xffffff));

    auto reject=[&]{
        uint32_t cursor=slot(dense);
        const auto untouched=storage;
        assert(!plan(cursor)&&storage==untouched);
    };
    chain(dense);
    // Even after recycling a long suffix, landing exactly on the pool
    // limit is unsafe. A single additional removable slot makes it fit.
    constexpr unsigned boundary=16384-dense-1024;
    const battle::Ranges too_short{{prim(boundary),prim(dense)}};
    const battle::Ranges enough{{prim(boundary-1),prim(dense)}};
    top=slot(dense);
    assert(!battle::plan_redraw(list,too_short,prim(0),prim(2),top,late));
    top=slot(dense);
    assert(battle::plan_redraw(list,enough,prim(0),prim(2),top,late));
    assert(top==slot(boundary-1)&&late==prim(1));
    // A retained final node prevents reuse of all the holes below it.
    cell<uint32_t>(slot(dense-1))=prim(dense);
    cell<uint32_t>(prim(dense))=terminal;
    reject();
    link_node(dense-1,slot(5));reject(); // Cycle after every slot was seen.
    link_node(dense-1,0x8000);reject();  // Unmapped ordering table.
    link_node(dense-1,slot(40)+4);reject();
    link_node(dense-1,terminal);
    link_node(dense-2,terminal);reject(); // Last allocation never visited.
    link_node(dense-2,slot(dense-1));
    cell<uint32_t>(slot(dense-1))=0;reject();
}
int main(){
    mem::guest_page_table=pages;
    for(const auto& layout:engine_layouts){
        engine_layout=&layout;
        check_edition();
    }
    mem::guest_page_table=nullptr;
    puts("Battle pool headroom, dense redraw planning, retained links and invalid lists passed on both layouts.");
}
