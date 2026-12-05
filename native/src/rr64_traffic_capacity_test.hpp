#pragma once

#if defined(RR64_TRAFFIC_CAPACITY_TEST) || defined(RR64_EXTREME_TRAFFIC)
#ifdef __cplusplus
#define RR64_TRAFFIC_TEST_THROWS noexcept(false)
extern "C" {
#else
#define RR64_TRAFFIC_TEST_THROWS
#endif
void rr64_test_traffic_prepare(unsigned char* memory) RR64_TRAFFIC_TEST_THROWS;
int rr64_extreme_traffic_birth(unsigned char* memory, unsigned original, unsigned* candidate) RR64_TRAFFIC_TEST_THROWS;
unsigned rr64_test_traffic_allocation_units(unsigned char* memory, unsigned units) RR64_TRAFFIC_TEST_THROWS;
void rr64_test_traffic_initialize(unsigned char* memory, unsigned pool) RR64_TRAFFIC_TEST_THROWS;
unsigned rr64_test_traffic_table(unsigned char* memory) RR64_TRAFFIC_TEST_THROWS;
unsigned rr64_test_traffic_storage(unsigned char* memory) RR64_TRAFFIC_TEST_THROWS;
unsigned rr64_test_traffic_spawn_boundary(unsigned char* memory, unsigned count) RR64_TRAFFIC_TEST_THROWS;
void rr64_test_traffic_demo(unsigned char* memory) RR64_TRAFFIC_TEST_THROWS;
void rr64_test_traffic_local(unsigned char* memory) RR64_TRAFFIC_TEST_THROWS;
unsigned rr64_test_traffic_demo_reference(unsigned char* memory) RR64_TRAFFIC_TEST_THROWS;
#ifdef __cplusplus
}
#endif
#undef RR64_TRAFFIC_TEST_THROWS
#endif
