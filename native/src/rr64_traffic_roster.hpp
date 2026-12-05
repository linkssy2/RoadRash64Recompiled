#pragma once
#include "rr64_engine_layout.hpp"
#include "rr64_traffic_capacity_test.hpp"

namespace rr64::traffic {
inline constexpr unsigned capacity = 64;
#if defined(RR64_TRAFFIC_CAPACITY_TEST) || defined(RR64_EXTREME_TRAFFIC)
inline unsigned table(unsigned char *memory) { return rr64_test_traffic_table(memory); }
inline unsigned storage(unsigned char *memory) { return rr64_test_traffic_storage(memory); }
#else
inline unsigned table(unsigned char *) { return 0x800D76E0u; }
inline unsigned storage(unsigned char *) { return 20; }
#endif
inline bool read_entity(unsigned char *memory, unsigned index, unsigned &value) {
    return index < storage(memory) && engine::read_u32(memory, table(memory) + index * 4, value);
}
inline unsigned entity(unsigned char *memory, unsigned index) {
    unsigned value = 0;
    read_entity(memory, index, value);
    return value;
}
}
