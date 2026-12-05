#include "rr64_traffic_capacity_test.hpp"
#include "rr64_engine_layout.hpp"
#include "rr64_campaign_coop.hpp"
#include "rr64_local_players.hpp"
#include "rr64_netplay.hpp"
#include "rr64_prediction_replay.hpp"
#include "rr64_thrash_options.hpp"
#include "rr64_local_race_options.hpp"
#ifdef RR64_EXPERIMENTAL_COURSE
#include "rr64_experimental_course.hpp"
#endif
#include <algorithm>
#include <bit>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

namespace {
using namespace rr64::engine;
constexpr unsigned count_address=0x800BC9C8, pool_address=0x800D37EC;
constexpr unsigned stride=0x360, trailer_bytes=288, header_bytes=16, table_bytes=256;
constexpr unsigned magic=0x52525443, guard=0x43545252;
unsigned word(unsigned char* memory,unsigned address) {
    unsigned value=0;
    if(!read_u32(memory,address,value))throw std::runtime_error("Traffic capacity test: invalid guest word");
    return value;
}
bool valid_count(unsigned count) {return count==8 || count==20 || count==24 || count==28 || count==32 || count==64;}
unsigned requested() {
#ifndef RR64_TRAFFIC_CAPACITY_TEST
    return 64u;
#else
    static const unsigned value=[] {
        const char* text=std::getenv("RR64_TEST_TRAFFIC_CAPACITY");
        if(!text || !*text)return 20u;
        for(unsigned count:{20u,24u,28u,32u,64u}) {
            char expected[3];std::snprintf(expected,sizeof(expected),"%u",count);
            if(!std::strcmp(text,expected))return count;
        }
        throw std::runtime_error("Traffic capacity test: RR64_TEST_TRAFFIC_CAPACITY must be 20, 24, 28, 32 or 64");
    }();
    return value;
#endif
}
bool demo_requested() {
#ifndef RR64_TRAFFIC_CAPACITY_TEST
    return false;
#else
    static const bool enabled=[] {
        const char* text=std::getenv("RR64_TEST_TRAFFIC_DEMO");
        if(!text || !*text)return false;
        if(!std::strcmp(text,"1"))return true;
        throw std::runtime_error("Traffic capacity test: RR64_TEST_TRAFFIC_DEMO must be 1 or unset");
    }();
    return enabled;
#endif
}
bool demo_context(unsigned char* memory,unsigned mode) {
    return demo_requested() && (mode==0x09 || mode==0x0A) &&
           word(memory,local_race::humans)==0 && word(memory,0x800D8524)==1;
}
bool isolated_offline() {
    if(rr64::netplay::get_physics_rules().active || rr64::prediction::active() ||
       rr64::campaign_coop::enabled.load())return false;
#ifdef RR64_EXPERIMENTAL_COURSE
    if(rr64::experimental_course::active())return false;
#endif
    return true;
}
bool local_requested() {
#ifndef RR64_TRAFFIC_CAPACITY_TEST
    return false;
#else
    static const bool enabled=[] {
        const char* text=std::getenv("RR64_TEST_TRAFFIC_LOCAL");
        if(!text || !*text)return false;
        if(!std::strcmp(text,"1"))return true;
        throw std::runtime_error("Traffic capacity test: RR64_TEST_TRAFFIC_LOCAL must be 1 or unset");
    }();
    return enabled;
#endif
}
// Walk the same native pool headers as collision scratch admission.
bool allocation_fits(unsigned char* memory,unsigned bytes,unsigned owned=0,unsigned pool_index=0) {
    unsigned pointer=word(memory,0x800BBD00+pool_index*4);bool found=false;
    bytes=(bytes+7u)&~7u;
    for(unsigned visits=0;visits<131072;++visits) {
        if((pointer&7) || !valid_guest_range(pointer,8))return false;
        const unsigned size=word(memory,pointer);
        std::uint8_t busy=0,pad=0;std::uint16_t alignment=0;
        read_u8(memory,pointer+6,busy);read_u8(memory,pointer+7,pad);read_u16(memory,pointer+4,alignment);
        if(!size)return busy!=0 && found;
        const unsigned payload=pointer+8+pad;
        if(!alignment || alignment>256 || (alignment&(alignment-1)) || pad>=alignment ||
           (payload&(alignment-1)) || (size&7) || !valid_guest_range(pointer,8+pad+size))return false;
        if(size>=bytes && (owned ? busy && payload==owned : !busy))found=true;
        const unsigned next=pointer+8+pad+size;
        if(next<=pointer)return false;
        pointer=next;
    }
    return false;
}
const char* scene_headroom(unsigned char* memory,unsigned& free) {
    const unsigned base=word(memory,0x8009DC54),capacity=word(memory,0x800BC9B4);
    if((capacity!=100 && capacity!=125) || !base || (base&7) ||
       !valid_guest_range(base,capacity*0x148))return "scene-pool-invalid";
    unsigned node=word(memory,0x800BBCF0);
    free=0;
    while(node) {
        if(free==capacity || node<base || (node-base)%0x148 ||
           (node-base)/0x148>=capacity)return "scene-free-list-invalid";
        ++free;node=word(memory,node+0x3C);
    }
    return free?nullptr:"scene-pool-full";
}
const char* graph_headroom(unsigned char* memory,unsigned& free) {
    const unsigned base=word(memory,0x8009DC40),capacity=word(memory,0x800BC9BC);
    if((capacity!=1500 && capacity!=2500) || !base || (base&7) ||
       !valid_guest_range(base,capacity*24))return "graph-pool-invalid";
    unsigned node=word(memory,0x800BACD0);
    free=0;
    while(node) {
        if(free==capacity || node<base || (node-base)%24 ||
           (node-base)/24>=capacity)return "graph-free-list-invalid";
        std::uint16_t link=0;read_u16(memory,node+8,link);++free;
        node=link?node+static_cast<std::int16_t>(link)*8:0;
    }
    return free?nullptr:"graph-pool-full";
}
unsigned trailer(unsigned char* memory,unsigned& count) {
    const unsigned pool=word(memory,pool_address);
    count=word(memory,count_address);
    if(!pool) {count=20;return 0;}
    if(!valid_count(count) || (pool&7) || !valid_guest_range(pool,count*stride+trailer_bytes))
        throw std::runtime_error("Traffic capacity test: invalid owned car pool extent");
    const unsigned address=pool+count*stride;
    if(word(memory,address)!=magic || word(memory,address+4)!=count ||
       word(memory,address+8)!=pool || word(memory,address+12)!=(magic^pool^count))
        throw std::runtime_error("Traffic capacity test: roster ownership marker changed");
    for(unsigned i=0;i<16;i+=4)
        if(word(memory,address+header_bytes+table_bytes+i)!=guard)
            throw std::runtime_error("Traffic capacity test: roster end guard changed");
    return address;
}
}

extern "C" void rr64_test_traffic_prepare(unsigned char* memory) noexcept(false) {
    const unsigned original=word(memory,count_address);
    if(!valid_count(original))throw std::runtime_error("Traffic capacity test: unsupported native pool count");
    const unsigned count=original==8?8:requested();
    write_u32(memory,count_address,count);
    std::fprintf(stderr,"[RR64-TRAFFIC-CAPACITY] requested=%u native=%u allocated=%u stride=%u trailer=%u\n",
                 requested(),original,count,stride,trailer_bytes);
}
extern "C" unsigned rr64_test_traffic_allocation_units(unsigned char* memory,unsigned units) noexcept(false) {
    const unsigned count=word(memory,count_address);
    if(!valid_count(count) || units!=count*stride/32)
        throw std::runtime_error("Traffic capacity test: allocation instruction contract changed");
    if(!allocation_fits(memory,count*stride+trailer_bytes))
        throw std::runtime_error("Traffic capacity test: native heap lacks validated pool space");
    return units+trailer_bytes/32;
}
extern "C" void rr64_test_traffic_initialize(unsigned char* memory,unsigned pool) noexcept(false) {
    const unsigned count=word(memory,count_address);
    if(!valid_count(count) || (pool&7) || !valid_guest_range(pool,count*stride+trailer_bytes) ||
       word(memory,pool_address)!=pool || !allocation_fits(memory,count*stride+trailer_bytes,pool))
        throw std::runtime_error("Traffic capacity test: native allocation ownership check failed");
    const unsigned address=pool+count*stride;
    for(unsigned i=0;i<trailer_bytes;i+=4)write_u32(memory,address+i,0);
    write_u32(memory,address,magic);write_u32(memory,address+4,count);
    write_u32(memory,address+8,pool);write_u32(memory,address+12,magic^pool^count);
    for(unsigned i=0;i<16;i+=4)write_u32(memory,address+header_bytes+table_bytes+i,guard);
    std::fprintf(stderr,"[RR64-TRAFFIC-CAPACITY] pool=%08X table=%08X owned_bytes=%u storage=%u\n",
                 pool,address+header_bytes,count*stride+trailer_bytes,count);
}
extern "C" unsigned rr64_test_traffic_table(unsigned char* memory) noexcept(false) {
    unsigned count=0;const unsigned address=trailer(memory,count);
    return address?address+header_bytes:0x800D76E0u;
}
extern "C" unsigned rr64_test_traffic_storage(unsigned char* memory) noexcept(false) {
    unsigned count=0;trailer(memory,count);return count;
}
extern "C" int rr64_extreme_traffic_birth(unsigned char* memory, unsigned original_bits, unsigned* candidate_bits) noexcept(false) {
#ifdef RR64_TRAFFIC_CAPACITY_TEST
    return 1;
#else
    if (!rr64::local_race_options::extreme_traffic() || rr64::prediction::active()) return 1;
#ifdef RR64_EXPERIMENTAL_COURSE
    if (rr64::experimental_course::active()) return 1;
#endif
    if (!is_live_race_transition(word(memory,globals::main_mode),word(memory,globals::pending_mode))) return 1;
    if (!candidate_bits) return 0;
    const float original=std::bit_cast<float>(original_bits),extended=std::bit_cast<float>(*candidate_bits);
    if (!std::isfinite(original) || !std::isfinite(extended) || original<0 || extended<original) return 0;
    const unsigned count=word(memory,0x800A6528),storage=rr64_test_traffic_storage(memory);
    if (count>storage || count>64) return 0;
    std::array<float,64> occupied{};
    const unsigned table=rr64_test_traffic_table(memory);
    for (unsigned i=0;i<count;++i) {
        const unsigned car=word(memory,table+i*4);
        if (!valid_guest_range(car,0x338) || !read_float(memory,car+0x24,occupied[i]) || !std::isfinite(occupied[i])) return 0;
    }
    // Stay inside the existing terrain-supported birth interval. A full gap
    // defers this birth; it never teleports a live car or forces a brake release.
    constexpr float spacing=76.f;
    for (unsigned attempt=0;attempt<20;++attempt) {
        const float candidate=extended-attempt*spacing;
        if (candidate<original) break;
        bool free=true;
        for (unsigned i=0;i<count;++i) if (std::abs(candidate-occupied[i])<spacing) {free=false;break;}
        if (free) {*candidate_bits=std::bit_cast<unsigned>(candidate);return 1;}
    }
    return 0;
#endif
}
extern "C" unsigned rr64_test_traffic_spawn_boundary(unsigned char* memory,unsigned count) noexcept(false) {
    const unsigned storage=rr64_test_traffic_storage(memory);
    const auto status=rr64::netplay::get_physics_rules();
    const unsigned mode=word(memory,globals::main_mode),pending=word(memory,globals::pending_mode);
    const char* reason="native-context";
    bool expanded=false;
#ifndef RR64_TRAFFIC_CAPACITY_TEST
    if (!rr64::prediction::active() && !rr64::campaign_coop::enabled.load() &&
        rr64::local_race_options::extreme_traffic() && is_live_race_transition(mode,pending)) {
#ifdef RR64_EXPERIMENTAL_COURSE
        expanded = !rr64::experimental_course::active();
#else
        expanded = true;
#endif
        reason = "extreme-traffic";
    }
#else
    if(status.active)reason="online";
    else if(rr64::prediction::active())reason="prediction";
    else if(rr64::campaign_coop::enabled.load())reason="campaign-coop";
#ifdef RR64_EXPERIMENTAL_COURSE
    else if(rr64::experimental_course::active())reason="imported-course";
#endif
    else if(is_live_race_transition(mode,pending) && demo_context(memory,mode)) {
        expanded=true;reason="private-density-stress-demo";
    }
    else if(is_live_race_transition(mode,pending) &&
            ((rr64_thrash_options_active() && (mode==0x12 || mode==0x13)) ||
             (rr64::local_players::active.load() && (mode==0x17 || mode==0x18 || mode==0x1C || mode==0x1D)))) {
        expanded=true;reason="offline-configurable-race";
    }
#endif
    unsigned limit=std::min(storage,expanded?requested():20u),scene_free=0,graph_free=0;
#ifdef RR64_TRAFFIC_CAPACITY_TEST
    if(status.active && count>20 && !expanded)
        throw std::runtime_error("Traffic capacity test: extended roster survived into online play");
#endif
    if(expanded && count<limit) {
        const char* failure=scene_headroom(memory,scene_free);
        if(!failure)failure=graph_headroom(memory,graph_free);
        // Exact native construction across all supported traffic models uses
        // at most three graph nodes, one 96-byte heap-zero request, and nine
        // heap-one requests totaling 5096 rounded bytes. Reserve split headers
        // and worst validated alignment padding for those nine requests.
        if(!failure && graph_free<3)failure="graph-pool-headroom";
        if(!failure && !allocation_fits(memory,96))failure="heap-zero-headroom";
        if(!failure && !allocation_fits(memory,5096+9*(8+256),0,1))failure="heap-one-headroom";
        // 0CD34 loads one aligned source payload into pool five. The largest
        // supported traffic resource is 20288 bytes; cached models need less.
        if(!failure && !allocation_fits(memory,20288,0,5))failure="source-heap-headroom";
        if(failure) {
            reason=failure;limit=count;
        }
    }
    static unsigned last_limit=~0u,last_mode=~0u;static const char* last_reason=nullptr;
    if(last_limit!=limit || last_mode!=mode || last_reason!=reason) {
        std::fprintf(stderr,"[RR64-TRAFFIC-CAPACITY] mode=%u pending=%u effective_limit=%u storage=%u reason=%s live=%u scene_free=%u graph_free=%u\n",
                     mode,pending,limit,storage,reason,count,scene_free,graph_free);
        last_limit=limit;last_mode=mode;last_reason=reason;
    }
    // The native branch compares equality; this also rejects corrupt over-cap counts.
    return std::max(count,limit);
}
extern "C" void rr64_test_traffic_demo(unsigned char* memory) noexcept(false) {
    if(!demo_requested())return;
    const unsigned mode=word(memory,globals::main_mode);
    if(!isolated_offline() || !demo_context(memory,mode))
        throw std::runtime_error("Traffic capacity test: private demo constructor context rejected");
    // Fixed private density stress workload; native spawning and retirement
    // still govern every car. This is above the ordinary Heavy profile.
    write_u32(memory,0x800D8560,0x42C00000u); // 96.0
    std::fprintf(stderr,"[RR64-TRAFFIC-CAPACITY] private_demo=1 mode=%u humans=0 density=96 workload=density-stress requested=%u\n",mode,requested());
}
extern "C" void rr64_test_traffic_local(unsigned char* memory) noexcept(false) {
#ifndef RR64_TRAFFIC_CAPACITY_TEST
    if (rr64::local_race_options::extreme_traffic() && !rr64::prediction::active()) {
#ifdef RR64_EXPERIMENTAL_COURSE
        if (rr64::experimental_course::active()) return;
#endif
        write_u32(memory,0x800D8560,0x42800000u); // 64.0, native lifecycle and birth spacing still control occupancy.
    }
    return;
#endif
    if(!local_requested() || !isolated_offline() || !rr64::local_players::active.load() ||
       rr64_thrash_options_active())return;
    const unsigned mode=word(memory,globals::main_mode),pending=word(memory,globals::pending_mode);
    const unsigned humans=word(memory,local_race::humans),density=word(memory,0x800D8560);
    if((mode!=0x17 && mode!=0x1C) || pending!=mode || (humans!=2 && humans!=4))return;
    std::uint16_t reduced=0;read_u16(memory,0x800A4F28,reduced);
    if(density!=(reduced?0x40800000u:0x41100000u))return;
    // The shared scheduler reads this density immediately after the hook.
    write_u32(memory,0x800D8560,0x43400000u);
    std::fprintf(stderr,"[RR64-TRAFFIC-CAPACITY] private_local=1 mode=%u humans=%u density=192 workload=density-stress requested=%u\n",mode,humans,requested());
}
extern "C" unsigned rr64_test_traffic_demo_reference(unsigned char* memory) noexcept(false) {
    if(!demo_requested())return 0;
    const unsigned mode=word(memory,globals::main_mode),pending=word(memory,globals::pending_mode);
    if(!isolated_offline() || !is_live_race_transition(mode,pending) || !demo_context(memory,mode))return 0;
    // 6E8D8..6E8F0 feeds this selected sorted racer to the native birth
    // scheduler. The zero-human demo uses an AI reference; real races retain
    // the original human-only lifetime admission in traffic_lifetime.hpp.
    const unsigned total=word(memory,0x800A656C),selected=word(memory,0x800D7668);
    if(!total || total>kMaximumRacers || selected>=total)return 0;
    const unsigned actor=word(memory,0x800D77A0+selected*8);
    if(actor<0x800D8570 || (actor-0x800D8570)%0x118 || (actor-0x800D8570)/0x118>=total)return 0;
    static unsigned last_actor=0;
    if(actor!=last_actor) {
        std::fprintf(stderr,"[RR64-TRAFFIC-CAPACITY] demo_spawn_reference=%08X sorted_index=%u bounded_birth_reach=1000\n",actor,selected);
        last_actor=actor;
    }
    return actor;
}
