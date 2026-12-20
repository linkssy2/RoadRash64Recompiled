#include "rr64_engine_layout.hpp"
#include "rr64_native.hpp"
#include <cstdio>
#include <span>

namespace recomp { std::span<const std::uint8_t> get_rom(); }

namespace {
using namespace rr64::engine;

// The first word of each static USA mode record is the initializer called
// at 80048524. Several in-range records have no initializer at all.
bool prepare_mode(unsigned char *m, unsigned mode) {
    if (!is_valid_mode(mode)) return false;
    const unsigned record = globals::mode_records + mode * kModeRecordSize;
    unsigned init = 0;
    if (!read_u32(m, record, init)) return false;
    const auto rom = recomp::get_rom();
    const unsigned offset = record - kRdramBegin + 0xC00;
    if (offset + 4 > rom.size()) return init != 0;
    const unsigned expected = (unsigned(rom[offset]) << 24) | (unsigned(rom[offset+1]) << 16)
                            | (unsigned(rom[offset+2]) << 8) | rom[offset+3];
    if (!expected) return false;
    if (init != expected) {
        std::fprintf(stderr, "[RR64-MODE] mode=%u restoring init 0x%08X -> 0x%08X\n",
                     mode, init, expected);
        write_u32(m, record, expected);
    }
    return true;
}
}

extern "C" unsigned rr64_guard_mode_request(unsigned char *m, unsigned current, unsigned requested) {
    // Both normal and abort dispatch can insert the loading screen after
    // checking the requested mode. Its initializer is looked up first.
    if (current != 0x39 && requested != 0x39) prepare_mode(m, 0x39);
    if (prepare_mode(m, requested)) return requested;
    // Cancel before teardown. The boot sentinel and loading screen have no
    // menu to resume, so leave them through the normal main-menu dispatcher.
    const unsigned fallback = current == 0 || current == 0x39 ? 0x20 : current;
    if (fallback != current) {
        prepare_mode(m, fallback);
        rr64_coop_mode(m, fallback);
        rr64_thrash_options_mode(fallback);
        rr64_online_menu_mode_changed(fallback);
    }
    std::fprintf(stderr, "[RR64-MODE] rejected transition %u -> %u, using %u\n",
                 current, requested, fallback);
    write_u32(m, globals::pending_mode, fallback);
    return fallback;
}
