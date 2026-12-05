#include "../src/rr64_traffic_capacity_test.cpp"
#include "rr64_traffic_lifetime.hpp"
#include <vector>
#include <source_location>

namespace { bool extreme=false, online=false, imported=false; }
namespace rr64::netplay { PhysicsRules get_physics_rules() { PhysicsRules s{}; s.active=online; return s; } }
namespace rr64::local_race_options { bool extreme_traffic() { return extreme && !rr64::campaign_coop::enabled.load(); } }
namespace rr64::experimental_course { bool active() noexcept { return imported; } }
extern "C" int rr64_thrash_options_active() { return 0; }
void check(bool value, std::source_location at=std::source_location::current()) {
    if (!value) { std::fprintf(stderr,"Extreme traffic check failed: %u\n",at.line()); std::exit(1); }
}
int main() {
    using namespace rr64::engine;
    std::vector<unsigned char> memory(8*1024*1024); auto* m=memory.data();
    auto put=[&](unsigned a,unsigned v) { check(write_u32(m,a,v)); };
    auto heap=[&](unsigned index,unsigned base,unsigned bytes,bool busy=false) {
        put(0x800BBD00+index*4,base); put(base,bytes); put(base+4,0);
        write_u16(m,base+4,8); write_s8(m,base+6,busy);
        put(base+8+bytes,0); put(base+12+bytes,0); write_s8(m,base+14+bytes,1);
    };
    put(count_address,20); rr64_test_traffic_prepare(m); check(word(m,count_address)==64);
    heap(0,0x80200000,64*stride+trailer_bytes);
    check(rr64_test_traffic_allocation_units(m,64*stride/32)==64*stride/32+9);
    write_s8(m,0x80200006,1); put(pool_address,0x80200008);
    rr64_test_traffic_initialize(m,0x80200008);
    check(rr64_test_traffic_storage(m)==64);
    const unsigned table=rr64_test_traffic_table(m);
    put(table+63*4,0x80123400); check(word(m,table+63*4)==0x80123400);
    put(0x800A6528,64); put(0x80123428,63);
    check(rr64::traffic::floor_owner(m,0x80123400+0x238)==0x80123400);
    put(0x800A6528,65); check(rr64::traffic::floor_owner(m,0x80123400+0x238)==0);
    put(0x800A6528,0);
    heap(0,0x80400000,0x10000); heap(1,0x80420000,0x10000); heap(5,0x80440000,0x10000);
    put(0x8009DC54,0x80300000); put(0x800BC9B4,125); put(0x800BBCF0,0x80300000);
    put(0x8030003C,0);
    put(0x8009DC40,0x80310000); put(0x800BC9BC,2500); put(0x800BACD0,0x80310000);
    write_u16(m,0x80310008,3); write_u16(m,0x80310020,3); write_u16(m,0x80310038,0);
    put(globals::main_mode,0x1C); put(globals::pending_mode,0x1C);
    check(rr64_test_traffic_spawn_boundary(m,19)==20);
    extreme=true; check(rr64_test_traffic_spawn_boundary(m,63)==64);
    check(rr64_test_traffic_spawn_boundary(m,64)==64);
    online=true; check(rr64_test_traffic_spawn_boundary(m,63)==64); online=false;
    put(0x800BBCF0,0); check(rr64_test_traffic_spawn_boundary(m,42)==42); put(0x800BBCF0,0x80300000);
    imported=true; check(rr64_test_traffic_spawn_boundary(m,19)==20); imported=false;
    rr64::campaign_coop::enabled=true; check(rr64_test_traffic_spawn_boundary(m,19)==20); rr64::campaign_coop::enabled=false;
    { rr64::prediction::ReplayScope scope; check(rr64_test_traffic_spawn_boundary(m,19)==20); }
    put(globals::main_mode,0x20); put(globals::pending_mode,0x20);
    check(rr64_test_traffic_spawn_boundary(m,19)==20);
    online=true; check(rr64_test_traffic_spawn_boundary(m,64)==64); online=false;
    extreme=false; put(0x800D8560,0x41100000); rr64_test_traffic_local(m); check(word(m,0x800D8560)==0x41100000);
    extreme=true; rr64_test_traffic_local(m); check(word(m,0x800D8560)==0x42800000);
    put(globals::main_mode,0x12); put(globals::pending_mode,0x12);
    for(unsigned i=0;i<9;++i) {
        put(0x800A6528,i);
        unsigned candidate=std::bit_cast<unsigned>(1000.f);
        check(rr64_extreme_traffic_birth(m,std::bit_cast<unsigned>(350.f),&candidate));
        const float location=std::bit_cast<float>(candidate);
        check(location==1000.f-i*76.f && location>=350.f);
        const unsigned car=0x80200008+i*stride;
        put(table+i*4,car); write_float(m,car+0x24,location);
    }
    put(0x800A6528,9);
    unsigned candidate=std::bit_cast<unsigned>(1000.f);
    check(!rr64_extreme_traffic_birth(m,std::bit_cast<unsigned>(350.f),&candidate));
    check(candidate==std::bit_cast<unsigned>(1000.f));
    extreme=false; check(rr64_extreme_traffic_birth(m,std::bit_cast<unsigned>(350.f),&candidate));
    extreme=true; rr64::campaign_coop::enabled=true;
    check(rr64_extreme_traffic_birth(m,std::bit_cast<unsigned>(350.f),&candidate));
    rr64::campaign_coop::enabled=false;
    put(0x800A6528,65); check(!rr64_extreme_traffic_birth(m,std::bit_cast<unsigned>(350.f),&candidate));
    put(0x80200008+64*stride+header_bytes+table_bytes,0);
    bool rejected=false; try { rr64_test_traffic_storage(m); } catch(const std::runtime_error&) { rejected=true; }
    check(rejected);
    std::puts("Extreme traffic storage, cap, ownership, resource, exclusion and corruption checks passed");
}
