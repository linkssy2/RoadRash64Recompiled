#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <vector>
#include "miniz.h"
#include "xxHash/xxh3.h"

namespace rr64::launcher {
namespace fs = std::filesystem;

// Use native paths so a player's name need not fit the system code page.
#ifdef _WIN32
inline fs::path environment_path(const wchar_t* name) {
    wchar_t* value = nullptr;
    if (_wdupenv_s(&value, nullptr, name) != 0 || !value) return {};
    fs::path result(value);
    std::free(value);
    return result;
}
inline fs::path data() { return environment_path(L"RECOMPLAUNCHER_DATA"); }
inline fs::path input() { return environment_path(L"RR64_SETUP_ROM"); }
#else
inline fs::path environment_path(const char* name) {
    const char* value = std::getenv(name);
    return value ? fs::path(value) : fs::path{};
}
inline fs::path data() { return environment_path("RECOMPLAUNCHER_DATA"); }
inline fs::path input() { return environment_path("RR64_SETUP_ROM"); }
#endif

constexpr size_t rom_size = 32 * 1024 * 1024;
using Bytes = std::vector<uint8_t>;

inline Bytes read_file(const fs::path& path, bool allow_zip) {
    std::error_code ec;
    if (!fs::is_regular_file(path, ec)) return {};
    const auto size = fs::file_size(path, ec);
    if (ec || !size || size > 2 * rom_size || (!allow_zip && size != rom_size)) return {};
    std::ifstream stream(path, std::ios::binary);
    Bytes bytes(size);
    if (!stream.read(reinterpret_cast<char*>(bytes.data()), size)) return {};
    if (!allow_zip || size < 4 || bytes[0] != 'P' || bytes[1] != 'K') return bytes;

    // Read a single ROM into a fixed buffer. Never extract paths supplied by the archive.
    mz_zip_archive archive{};
    if (!mz_zip_reader_init_mem(&archive, bytes.data(), size, 0)) return {};
    Bytes rom;
    const auto count = mz_zip_reader_get_num_files(&archive);
    for (mz_uint i = 0; i < count && count <= 256; ++i) {
        mz_zip_archive_file_stat entry{};
        if (!mz_zip_reader_file_stat(&archive, i, &entry)) { rom.clear(); break; }
        if (entry.m_is_directory || entry.m_uncomp_size != rom_size) continue;
        if (!rom.empty()) { rom.clear(); break; }
        rom.resize(rom_size);
        if (!mz_zip_reader_extract_to_mem(&archive, i, rom.data(), rom.size(), 0)) {
            rom.clear();
            break;
        }
    }
    mz_zip_reader_end(&archive);
    return rom;
}

inline bool valid(const Bytes& rom, uint64_t hash) {
    return rom.size() == rom_size && XXH3_64bits(rom.data(), rom.size()) == hash;
}

inline void report(const char* message) {
    std::puts(message);
    std::fflush(stdout);
}

inline int prepare(const fs::path& filename, uint64_t expected_hash) {
    const auto folder = data();
    if (!folder.is_absolute()) return 21;
    const auto target = folder / filename;
    report("progress 0.01 Checking Road Rash 64");
    if (valid(read_file(target, false), expected_hash)) {
        report("progress 1 Already built");
        return 0;
    }

    auto rom = read_file(input(), true);
    // Normalize .v64 and .n64 before comparing the same hash as the game.
    if (rom.size() == rom_size) {
        if (rom[0] == 0x37) {
            for (size_t i = 0; i < rom_size; i += 2) std::swap(rom[i], rom[i + 1]);
        } else if (rom[0] == 0x40) {
            for (size_t i = 0; i < rom_size; i += 4) std::reverse(rom.begin() + i, rom.begin() + i + 4);
        }
    }
    if (!valid(rom, expected_hash)) {
        report("wrong-input game Choose an unmodified Road Rash 64 USA v1.0 ROM.");
        return 20;
    }

    report("progress 0.6 Importing verified ROM");
    std::error_code ec;
    fs::create_directories(folder, ec);
    if (ec) return 21;
    // Keep the done marker absent until a complete verified file can replace it.
    const auto stage = folder / (".rr64-setup-" + std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!fs::create_directory(stage, ec)) return 21;
    const auto pending = stage / filename;
    std::ofstream output(pending, std::ios::binary);
    output.write(reinterpret_cast<const char*>(rom.data()), rom.size());
    output.close();
    const bool wrote = output && valid(read_file(pending, false), expected_hash);
    if (wrote) fs::rename(pending, target, ec);
    const bool ready = wrote && !ec;
    if (!ready) fs::remove(pending, ec);
    fs::remove(stage, ec);
    if (!ready) return 21;
    report("progress 1 Ready");
    return 0;
}
} // namespace rr64::launcher
