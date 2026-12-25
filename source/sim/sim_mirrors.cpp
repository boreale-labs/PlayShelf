// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "sim/sim_mirrors.hpp"

#include <array>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <string_view>

#include <aurore/extern/nlohmann/json.hpp>
#include <lantern/lantern.hpp>

#include "core/sim_env.h"

namespace sim_lantern::mirrors
{
namespace
{
constexpr std::array<std::string_view, 2> HOSTS = { "https://north.mirrors.example.org/", "https://south.mirrors.example.org/" };
constexpr std::string_view                LISTS = "/chunks/";
constexpr size_t                          CHUNK = 64 << 10;   // the smallest there is: the demo's packages are small

struct Package
{
    std::string file, list;
};
std::mutex                     s_lock;
std::map<std::string, Package> s_packages;   // by their SHA-256

std::string mode()
{
    const char* m = sim_env("PULKA_SIM_MIRRORS");
    return m ? m : "";
}

std::string hex(std::string_view bytes)
{
    const auto text = lantern::to_hex(lantern::Sha256::of(bytes));
    return std::string(text.data(), 64);
}

std::string list_of(const std::string& file, const std::string& sha256)
{
    std::ifstream     in(file, std::ios::binary);
    const std::string bytes{ std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>() };
    nlohmann::json    chunks = nlohmann::json::array();
    for (size_t at = 0; at < bytes.size(); at += CHUNK) {
        const auto part = std::string_view(bytes).substr(at, CHUNK);
        chunks.push_back({ part.size(), hex(part) });
    }
    if (chunks.empty()) return "";
    return nlohmann::json{ { "schema", 1 }, { "sha256", sha256 }, { "size", bytes.size() },
                           { "chunker", { { "alg", "lantern-fixed-1" }, { "size", CHUNK } } }, { "chunks", std::move(chunks) } }.dump();
}
}   // namespace

bool there() { return !mode().empty(); }

std::string apps(const std::string& apps, const std::string& dir)
{
    auto doc = nlohmann::json::parse(apps, nullptr, false);
    if (!there() || !doc.is_object() || !doc.contains("items")) return apps;
    const std::lock_guard hold(s_lock);
    for (auto& item : doc["items"]) {
        const std::string sha256 = item.value("sha256", std::string());
        Package&          p = s_packages[sha256];
        if (p.file.empty()) {
            p.file = dir + item.value("file", std::string());
            p.list = list_of(p.file, sha256);
        }
        if (!p.list.empty()) item["chunks"] = { { "url", std::string(LISTS) + sha256 }, { "size", p.list.size() }, { "sha256", hex(p.list) } };
    }
    return doc.dump();
}

std::string list(const std::string& path)
{
    if (!path.starts_with(LISTS)) return "";
    const std::lock_guard hold(s_lock);
    const auto            it = s_packages.find(path.substr(LISTS.size()));
    return it == s_packages.end() ? "" : it->second.list;
}

std::string file(const std::string& sha256)
{
    const std::lock_guard hold(s_lock);
    const auto            it = s_packages.find(sha256);
    return it == s_packages.end() ? "" : it->second.file;
}

std::vector<std::string> sources(const std::string& sha256)
{
    std::vector<std::string> out;
    if (there())
        for (const std::string_view host : HOSTS) out.push_back(std::string(host) + "blobs/" + sha256);
    return out;
}

bool asked(const std::string& url)
{
    return there() && (url.starts_with(HOSTS[0]) || url.starts_with(HOSTS[1]));
}

bool wrong(const std::string& url) { return mode() == "wrong" && url.starts_with(HOSTS[0]); }

}   // namespace sim_lantern::mirrors
