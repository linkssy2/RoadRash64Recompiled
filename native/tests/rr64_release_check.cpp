// Standalone test. No ROM, game process, network access or browser required.
#include "rr64_release_check.hpp"
#include <cassert>
#include <iostream>
using namespace rr64::updates;
namespace {
std::string gh, gl, hash = std::string(64, 'a');
bool fail_page = false;
std::string fetch(const std::string& url, bool head) {
    if (head) return fail_page && url.starts_with(github) ? "" : "ok";
    if (url == gh_feed) return gh;
    if (url.find("/repository/files/") != std::string::npos)
        return "version https://git-lfs.github.com/spec/v1\noid sha256:" + hash + "\nsize 1234\n";
    return gl;
}
std::string release(bool lab, std::string tag, std::string suffix) {
    using Json = nlohmann::json;
    const auto name = "RoadRash64Recompiled-" + tag + suffix;
    Json item{{"tag_name", tag}, {"upcoming_release", false}, {"draft", false}, {"prerelease", false}};
    if (lab) {
        item["_links"]["self"] = std::string(gitlab) + "/-/releases/" + tag;
        item["assets"]["links"] = Json::array({Json{{"name", name}, {"url", std::string(gitlab) +
            "/-/raw/" + std::string(40, 'b') + "/" + tag + "/" + name + "?inline=false"}}});
    } else {
        item["html_url"] = std::string(github) + "/releases/tag/" + tag;
        item["assets"] = Json::array({Json{{"name", name}, {"state", "uploaded"}, {"size", 1234},
            {"digest", "sha256:" + hash}, {"browser_download_url", std::string(github) +
            "/releases/download/" + tag + "/" + name}}});
    }
    return Json::array({item}).dump();
}
}
int main() {
    for (auto platform : {win_suffix, linux_suffix}) {
        auto query = [platform]() { return check("1.5.2", platform, fetch); };
        gh = gl = "";
        fail_page = false;
        assert(query().message.find("unavailable") != std::string::npos);
        gh = release(false, "v1.6.1", platform);
        assert(query().page.starts_with(github));
        gl = release(true, "v1.10.1", platform);
        assert(query().page.starts_with(gitlab));
        gh.clear();
        assert(query().page.starts_with(gitlab));
        gh = release(false, "v1.10.1", platform);
        assert(query().page.starts_with(github));
        fail_page = true;
        assert(query().page.starts_with(gitlab));
        hash[0] = 'c';
        assert(query().page.empty());
        hash[0] = 'a';
        gl = release(true, "v1.5.2", platform);
        gh = release(false, "v2.0.0-beta", platform);
        assert(query().message.find("No newer") != std::string::npos);
        gl = release(true, "v2.0.0", "-Source.zip");
        gh = release(false, "v1.5.1", platform);
        assert(query().page.empty());
    }
    std::cout << "Windows and Linux release checks passed\n";
}

