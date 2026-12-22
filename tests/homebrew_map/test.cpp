// source/lantern_app/homebrew_map.cpp: entries mapped for the tab: file made
// absolute and https only, a bad one counted and left out, texts made safe.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "lantern_app/homebrew_map.hpp"

using namespace lantern_app;

namespace
{
lantern::Homebrew entry(const char* id, const char* name, const char* file)
{
    lantern::Homebrew h;
    h.id = id;
    h.name = name;
    h.platform = "switch";
    h.version = "1.2.0";
    h.package.format = "nro";
    h.package.file = file;
    h.package.size = 4096;
    return h;
}
}   // namespace

int main()
{
    HomebrewList list;
    const std::vector<lantern::Homebrew> entries = {
        entry("org.example.tide", "Tide Tool", "/files/tide.nro"),
        entry("org.example.cdn", "Cdn Tool", "https://cdn.example.org/cdn.nro"),
        entry("org.example.plain", "Plain", "http://shelf.example.org/plain.nro"),
        entry("org.example.blank", "", "/files/blank.nro"),
    };
    add_homebrew(list, entries, "https://shelf.example.org", "");
    CHECK(list.items.size() == 3 && list.skipped == 1);
    CHECK(list.items[0].url == "https://shelf.example.org/files/tide.nro");
    CHECK(list.items[1].url == "https://cdn.example.org/cdn.nro");
    CHECK(list.items[0].size == 4096 && list.items[0].name == "Tide Tool");
    CHECK(list.items[2].name == "org.example.blank");   // no name: the id

    // A port is listed when its data lies where § 8.6 allows, and counted as
    // skipped when it does not.
    lantern::Homebrew good = entry("org.example.frost", "Frost", "/files/frost.nro");
    good.kind = "port";
    good.port.emplace();
    good.port->data_root = "/switch/frost/";
    lantern::Homebrew bad = good;
    bad.id = "org.example.bad";
    bad.port->data_root = "/etc/";
    HomebrewList ports;
    add_homebrew(ports, std::vector<lantern::Homebrew>{good, bad}, "https://shelf.example.org", "");
    CHECK(ports.items.size() == 1 && ports.skipped == 1);

    // The same app under another id: its name and author, case aside; one
    // with no author is nobody's.
    HomebrewList same;
    std::vector<lantern::Homebrew> apps;
    for (const char* id : { "org.example.lamp", "org.example.lamp-switch2", "org.example.other", "org.example.anon", "org.example.anon2" })
        apps.push_back(entry(id, "Lamp", "/files/a.nro"));
    apps[0].author = "Noor";
    apps[1].author = "noor";
    apps[2].author = "Somebody";
    add_homebrew(same, apps, "https://shelf.example.org", "");
    CHECK(same_app(same, 0) == std::vector<size_t>{ 1 } && same_app(same, 1) == std::vector<size_t>{ 0 });
    CHECK(same_app(same, 2).empty() && same_app(same, 3).empty() && same_app(same, 99).empty());

    CHECK_DONE("homebrew map: files absolute and https, bad entries counted");
}
