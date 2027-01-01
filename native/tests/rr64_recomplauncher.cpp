// Offline test. Compile as C++20 with the runtime's miniz and xxHash headers,
// link miniz, and run without a game, ROM, network or player settings.
#include "rr64_recomplauncher.hpp"
#include <iostream>
#include <stdexcept>

namespace fs = std::filesystem;
using namespace rr64::launcher;

void require(bool ok) {
    if (!ok) throw std::runtime_error("Road Rash 64 setup regression");
}

int main() {
    const auto root = fs::temp_directory_path() / ("rr64-test-" +
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    require(fs::create_directory(root));
    const auto source = root / "test ROM.v64";
    const auto store = root / "test data";
    const fs::path name = "test.z64";
#ifdef _WIN32
    require(_wputenv_s(L"RECOMPLAUNCHER_DATA", store.c_str()) == 0);
    require(_wputenv_s(L"RR64_SETUP_ROM", source.c_str()) == 0);
#else
    require(setenv("RECOMPLAUNCHER_DATA", store.c_str(), 1) == 0);
    require(setenv("RR64_SETUP_ROM", source.c_str(), 1) == 0);
#endif
    require(data() == store && input() == source);
    Bytes fake(rom_size);
    fake[0] = 0x80;
    fake[1] = 0x37;
    fake[2] = 0x12;
    fake[3] = 0x40;
    const auto hash = XXH3_64bits(fake.data(), fake.size());
    const auto normalized = fake;
    std::swap(fake[0], fake[1]);
    std::swap(fake[2], fake[3]);
    require(prepare(name, hash) == 20);
    std::ofstream(source, std::ios::binary).write(reinterpret_cast<char*>(fake.data()), fake.size());
    require(prepare(name, hash ^ 1) == 20 && !fs::exists(store / name));
    require(prepare(name, hash) == 0 && read_file(store / name, false) == normalized);
    const auto imported = fs::last_write_time(store / name);
    require(fs::remove(source));
    require(prepare(name, hash) == 0 && fs::last_write_time(store / name) == imported);
    require(fs::remove(store / name) && fs::remove(store) && fs::remove(root));
    std::cout << "RR64 offline setup passed\n";
}

