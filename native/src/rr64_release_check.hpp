#pragma once

#include <SDL3/SDL.h>
#ifdef _WIN32
#include <Windows.h>
#endif
#include "json/json.hpp"
#include <array>
#include <chrono>
#include <future>
#include <optional>
#include <regex>
#include <string>

// Standalone launcher only. The browser handles downloads and manual installation.
namespace rr64::updates {
using Version = std::array<int, 3>;
struct Offer {
    Version version{};
    std::string tag, page, platform_file, digest;
    uint64_t size = 0;
};
struct Result {
    std::string message, page;
};
constexpr auto github = "https://github.com/linkssy2/RoadRash64Recompiled";
constexpr auto gitlab = "https://gitlab.com/linkssy4/road-rash-64-recompiled";
constexpr auto gh_feed = "https://api.github.com/repos/linkssy2/RoadRash64Recompiled/releases?per_page=30";
constexpr auto gl_api = "https://gitlab.com/api/v4/projects/90893313";
constexpr auto win_suffix = "-Win64.zip";
constexpr auto linux_suffix = "-Linux-Experimental.zip";

inline bool managed() {
    const char* manager = SDL_getenv("RECOMPLAUNCHER");
    const char* data = SDL_getenv("RECOMPLAUNCHER_DATA");
    return (manager && std::string(manager) == "1") || (data && *data) || SDL_getenv("QUIVER") != nullptr;
}

inline std::optional<Version> parse(const std::string& tag) {
    static const std::regex stable(R"(^v([0-9]{1,5})\.([0-9]{1,5})\.([0-9]{1,5})$)");
    std::smatch m;
    if (!std::regex_match(tag, m, stable)) return {};
    return Version{std::stoi(m[1]), std::stoi(m[2]), std::stoi(m[3])};
}

// Use the operating system's curl directly, without a shell, curlrc, credentials or redirects.
inline std::string request(const std::string& url, bool head) {
#ifdef _WIN32
    char directory[MAX_PATH];
    const auto length = GetSystemDirectoryA(directory, MAX_PATH);
    if (!length || length >= MAX_PATH) return {};
    const std::string curl = std::string(directory) + "\\curl.exe";
#else
    const std::string curl = "/usr/bin/curl";
#endif
    const char* args[] = {curl.c_str(), "-q", "--silent", "--fail", "--globoff", "--proto", "=https",
        "--max-time", "7", "--max-filesize", "2097152", "--user-agent", "RoadRash64-UpdateCheck",
        "--write-out", "\n%{http_code}", head ? "--head" : "--get", url.c_str(), nullptr};
    auto props = SDL_CreateProperties();
    if (!props) return {};
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, args);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
    SDL_SetBooleanProperty(props, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);
    auto process = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (!process) return {};
    size_t n = 0;
    auto bytes = static_cast<char*>(SDL_ReadProcess(process, &n, nullptr));
    SDL_DestroyProcess(process);
    std::string body;
    if (bytes && n > 4 && n <= 2097156 && std::string_view(bytes + n - 4, 4) == "\n200")
        body.assign(bytes, n - 4);
    SDL_free(bytes);
    return body;
}

using Fetch = std::string (*)(const std::string&, bool);
inline std::optional<Offer> read_feed(bool lab, const std::string& suffix, Version installed, Fetch fetch) {
    using Json = nlohmann::json;
    const auto text = fetch(lab ? std::string(gl_api) + "/releases?per_page=30" : gh_feed, false);
    const auto list = Json::parse(text.begin(), text.end(), nullptr, false);
    if (!list.is_array()) return {};
    Offer best;
    std::string commit;
    for (const auto& item : list) {
        try {
            if (!item.is_object() || item.value("draft", false) || item.value("prerelease", false)
                || item.value("upcoming_release", lab)) continue;
            const auto tag = item.at("tag_name").get<std::string>();
            const auto version = parse(tag);
            if (!version || *version <= best.version) continue;
            const std::string page = (lab ? std::string(gitlab) + "/-/releases/" : std::string(github) + "/releases/tag/") + tag;
            if ((lab ? item.at("_links").at("self") : item.at("html_url")) != page) continue;
            const auto& assets = lab ? item.at("assets").at("links") : item.at("assets");
            if (!assets.is_array()) continue;
            const std::string filename = "RoadRash64Recompiled-" + tag + suffix;
            const Json* asset = nullptr;
            for (const auto& entry : assets) {
                if (!entry.is_object() || entry.value("name", "") != filename) continue;
                if (asset) return {};
                asset = &entry;
            }
            if (!asset) continue;
            Offer candidate{*version, tag, page, filename};
            if (lab) {
                const std::string prefix = std::string(gitlab) + "/-/raw/";
                const auto url = asset->at("url").get<std::string>();
                const auto id = url.substr(prefix.size(), 40);
                if (!std::regex_match(id, std::regex("[0-9a-f]{40}")) ||
                    url != prefix + id + "/" + tag + "/" + filename + "?inline=false") continue;
                commit = id;
            } else {
                if (asset->at("state") != "uploaded" || asset->at("browser_download_url") !=
                    std::string(github) + "/releases/download/" + tag + "/" + filename) continue;
                const auto digest = asset->at("digest").get<std::string>();
                if (!std::regex_match(digest, std::regex("sha256:[0-9a-f]{64}")) ||
                    !asset->at("size").is_number_unsigned()) continue;
                candidate.digest = digest.substr(7);
                candidate.size = asset->at("size").get<uint64_t>();
                if (!candidate.size) continue;
            }
            best = candidate;
        } catch (const Json::exception&) { continue; }
          catch (const std::out_of_range&) { continue; }
    }
    if (best.tag.empty() && !list.empty()) return {};
    if (best.version > installed && lab) {
        const auto pointer = fetch(std::string(gl_api) + "/repository/files/" + best.tag + "%2F" +
            best.platform_file + "/raw?ref=" + commit + "&lfs=false", false);
        std::smatch m;
        if (!std::regex_match(pointer, m, std::regex(
            "version https://git-lfs\\.github\\.com/spec/v1\\noid sha256:([0-9a-f]{64})\\nsize ([1-9][0-9]{0,12})\\n"))) return {};
        best.digest = m[1];
        best.size = std::stoull(m[2]);
    }
    return best;
}

inline Result check(const std::string& current, const std::string& suffix, Fetch fetch = request) {
    if (managed()) return {"Updates are managed externally.", {}};
    const auto installed = parse("v" + current);
    const Result offline{"Update check unavailable. Please retry later. You can still play offline.", {}};
    if (!installed) return offline;
    auto lab = std::async(std::launch::async, read_feed, true, suffix, *installed, fetch);
    auto a = read_feed(false, suffix, *installed, fetch);
    auto b = lab.get();
    if (!a && !b) return offline;
    if (!a || (b && b->version > a->version)) a.swap(b);
    const std::string partial = b ? "" : " Only one service responded.";
    if (a->version <= *installed) return {"No newer compatible build found." + partial, {}};
    const bool same = b && b->version == a->version;
    if (same && (a->digest != b->digest || a->size != b->size || a->platform_file != b->platform_file))
        return {"Release files disagree. Please retry later.", {}};
    if (fetch(a->page, true).empty()) {
        if (!same || fetch(b->page, true).empty()) return offline;
        a.swap(b);
    }
    return {"Download " + a->platform_file + " and extract to a new folder. Keep your saves and old installation." + partial, a->page};
}
} // namespace rr64::updates

