// action/report_privacy_logic, through the kit's util/outgoing as the app sets
// it: a whole report and the files sent with it, holding made-up servers, title
// databases, consoles, names and credentials, keep none of them, and still say
// which server a line is about.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <algorithm>
#include <string>
#include <vector>

#include "action/report_privacy_logic.hpp"
#include "check.h"
#include "temp_dir.hpp"
#include "util/config.hpp"
#include "util/log_upload.hpp"
#include "util/outgoing.hpp"

namespace
{
constexpr const char* UID = "6f1c2a8e-4b7d-4e2a-9c31-8d5e2f0a7b14";
constexpr const char* PEER = "0b9d7c55-1f2e-4a3b-8c4d-5e6f70819203";
constexpr const char* PINNED = "77aa11bb-22cc-43dd-84ee-55ff66007788";

lantern_kit::Server server(const char* id, const char* name, const char* lan, const char* wan, const char* uid = "")
{
    lantern_kit::Server s;
    s.id = id;
    s.name = name;
    s.lan_url = lan;
    s.wan_url = wan;
    s.uid = uid;
    return s;
}

report_privacy::Known known()
{
    report_privacy::Known k;
    k.servers = {
        server("00112233aabbccdd", "Chez Camille", "https://192.168.1.50:8443", "https://camille:hunter2@Shelf.example.org/hidden/base/", UID),
        server("8899aabbccddeeff", "Lantern", "https://nas:9443", "https://[2001:db8::42]:8443"),
        server("1234567890abcdef", "", "https://attic.lan", ""),
    };
    report_privacy::read_config("{\"title_sources\": [\"https://nx-meta.nlib.cc/index.json\","
                                " \"https://db.example.net/u/s3cr3tpath/index.json?key=q1w2e3\","
                                " \"https://github.com/camille-r/titles/releases/latest/download/manifest.json\", 4],"
                                " \"custom_servers\": [\"clock.example.com\"]}", k);
    k.peer_uid = PEER;
    k.pinned_uids = { PINNED };
    return k;
}

std::string clean(const std::string& text) { return outgoing::clean(text); }

void test_lines()
{
    // The server known by its number, its address on this network or not.
    CHECK(clean("GET shelf.example.org/api/apps: 200 in 12 ms") == "GET <server-1>/api/apps: 200 in 12 ms");
    CHECK(clean("GET 192.168.1.50:8443/api/apps: 200") == "GET <server-1>:8443/api/apps: 200");
    CHECK(clean("library: Chez Camille could not be read: timeout") == "library: <server-1> could not be read: timeout");
    CHECK(clean(std::string("uid ") + UID + ", server 8899aabbccddeeff") == "uid <server-1>, server <server-2>");
    CHECK(clean("from SHELF.EXAMPLE.ORG/hidden/base/files/a.nsp?sig=zz9") == "from <server-1>/files/a.nsp?...");
    CHECK(clean("from [2001:db8::42]:8443/x") == "from [<server-2>]:8443/x");
    CHECK(clean("from attic.lan/x") == "from <server-3>/x");

    // A host of one word: where a host stands, not elsewhere.
    CHECK(clean("GET nas:9443/api: 200") == "GET <server-2>:9443/api: 200");
    CHECK(clean("Could not resolve host: nas") == "Could not resolve host: <server-2>");
    CHECK(clean("Failed to connect to nas port 9443") == "Failed to connect to <server-2> port 9443");
    CHECK(clean("https://nas:9443/a?b=c") == "https://<server-2>:9443/a?...");
    CHECK(clean("a nas is a word, Lantern too") == "a nas is a word, Lantern too");

    // The title databases: the user's by number, a secret in the path with it; Pulka's stay.
    CHECK(clean("fetching 12 bytes from db.example.net/u/s3cr3tpath/titles.pack") == "fetching 12 bytes from <source-1>/titles.pack");
    CHECK(clean("source db.example.net/u/s3cr3tpath/index.json skipped") == "source <source-1> skipped");
    CHECK(clean("source github.com/camille-r/titles/releases/latest/download/manifest.json: ok") == "source <source-2>: ok");
    for (const char* url : config::DEFAULT_TITLE_SOURCES) CHECK(clean(url) == url);
    CHECK(clean("ntp_server set to clock.example.com") == "ntp_server set to <time-1>");

    // The consoles.
    CHECK(clean(std::string(PEER) + " " + PINNED) == "<id> <console-1>");
    CHECK(clean("written as 2026-12-01_10-11-12_0f1e2d3c4b5a6978.zip") == "written as 2026-12-01_10-11-12_<id>.zip");

    // Addresses of servers removed since, or typed once.
    CHECK(clean("install from an address: old.example.com:444/tok3n/game.nsp") == "install from an address: <server>/...");
    CHECK(clean("https://u:p4ss@old.example.com/a.") == "https://<login>@<server>/....");
    CHECK(clean("Could not resolve host: old.example.com") == "Could not resolve host: <server>");
    CHECK(clean("GET 203.0.113.9:8443/tok3n/a: 404") == "GET <ip>:8443/...: 404");
    CHECK(clean("GET old.lan/tok3n/a: 404") == "GET <lan-host>/...: 404");
}

// What a report says of Pulka itself is left alone.
void test_kept()
{
    for (const char* line : {
             "app version : 0.9.0 (commit abc1234)", "firmware    : 23.6.0", "atmosphere  : 1.11.1 (detected)",
             "logs/sessions/session_20261222_101500.txt: did not end", "sd:/config/pulka/config.json 3.5 MB/s",
             "GET api.nlib.cc/nx/0100000000010000?fields=name: 200", "https://github.com/boreale-labs/Pulka/releases?page=2",
             "#0  Pulka.nro + 0x1234 (main.cpp:123)", "romfs:/data/ca-bundle.pem", "pack 1/2: read/write, e.g. names",
             "0123456789abcdef0123456789abcdef.nca written", "plan: 0100000000010000 v65536" })
        CHECK(clean(line) == line);
}

void test_whole_report()
{
    const std::string journal =
        "[10:15:00] I library: library: Chez Camille could not be read: Could not resolve host: shelf.example.org\n"
        "[10:15:01] D net: GET 192.168.1.50:8443/hidden/base/api/apps: 0 (curl 7) in 3 ms, 0 B, Failed to connect to nas port 9443\n"
        "[10:15:02] D titledb: source db.example.net/u/s3cr3tpath/index.json?key=q1w2e3\n"
        "[10:15:03] I install: install from an address: https://camille:hunter2@gone.example.com/tok3n/a.nsp?sig=zz9\n"
        "[10:15:04] V peer: " + std::string(PINNED) + " at 192.168.1.77:47116, this one " + PEER + ", server " + UID + "\n";
    std::vector<log_upload::Part> parts = {
        { "report", "=== Pulka diagnostic ===\nfirmware    : 23.6.0\n\n=== last lines logged (oldest first) ===\n" + journal },
        { "logs/sessions/session_20261222_101500.txt", journal },
        { "config.json", "{\n \"title_sources\": [\"https://db.example.net/u/s3cr3tpath/index.json?key=q1w2e3\"],\n"
                         " \"custom_servers\": [\"clock.example.com\"],\n \"theme\": \"dark\"\n}\n" },
    };
    outgoing::clean(parts);
    for (const log_upload::Part& p : parts) {
        for (const char* secret : { "Camille", "camille", "hunter2", "example", "192.168", "s3cr3t", "q1w2e3", "tok3n", "zz9", "to nas",
                                    PEER, PINNED, UID })
            CHECK(!p.content.contains(secret));
        CHECK(outgoing::clean(p.content) == p.content);   // cleaned twice, as a report sent is
    }
    CHECK(parts[1].content.contains("<server-1>:8443/hidden/base/api/apps: 0 (curl 7)"));
    CHECK(parts[1].content.contains("<console-1> at <lan-ip>:47116, this one <id>, server <server-1>"));
    CHECK(parts[2].content == "{\n \"title_sources\": [\"https://<source-1>\"],\n \"custom_servers\": [\"<time-1>\"],\n \"theme\": \"dark\"\n}\n");
}

// The agent's journal, sent with the report: an agent from before it hid them
// itself writes the console id in every name the link gives it.
void test_agent_journal()
{
    std::vector<log_upload::Part> parts = {
        { "agent.log", "10:00:00.000 D link attempt 1: 192.168.1.20:1883, version 5.0, base home/0a1b2c3d\n"
                       "10:00:00.100 V mqtt publish homeassistant/device/boreale_0a1b2c3d/config: 9120 B, retained\n"
                       "10:00:00.200 V mqtt   filter home/0a1b2c3d/pulka/+/set (qos 1)\n"
                       "10:00:00.300 D link client bl-0a1b2c3d-link, library shelf.example.org\n" },
    };
    outgoing::clean(parts);
    for (const char* secret : { "0a1b2c3d", "192.168", "example" }) CHECK(!parts[0].content.contains(secret));
    CHECK(parts[0].content.contains("publish homeassistant/device/boreale_<id>/config: 9120 B, retained"));
}
}   // namespace

int main()
{
    TempDir tmp("report_privacy", TempDir::Enter);

    // A config.json that is none, or not as it should be: nothing in it.
    report_privacy::Known none;
    report_privacy::read_config("{", none);
    report_privacy::read_config("{\"title_sources\": 3}", none);
    CHECK(none.sources.empty() && report_privacy::words(none).empty());
    // The sources of homebrew added: their address and their name; Bivouac's is everybody's.
    report_privacy::Known read;
    report_privacy::read_homebrew_sources("{\"schema\":1,\"sources\":[{\"address\":\"https://boreale-labs.github.io/Bivouac/api/1/source.json\",\"name\":\"Bivouac\"},"
                                          "{\"address\":\"https://camille.example.org/hb/source.json\",\"name\":\"Camille's makers\"},3,{}]}", read);
    CHECK(read.sources == std::vector<std::string>{ "https://camille.example.org/hb/source.json" });
    const auto hidden = report_privacy::words(read);
    CHECK(std::ranges::any_of(hidden, [](const auto& w) { return w.value == "camille.example.org"; }));
    CHECK(std::ranges::any_of(hidden, [](const auto& w) { return w.value == "Camille's makers"; }));
    report_privacy::read_homebrew_sources("[]", read);
    CHECK(read.sources.size() == 1);

    outgoing::add_words([]() { return report_privacy::words(known()); });
    outgoing::add_rule([](const std::string& text) { return report_privacy::hide_addresses(text, known()); });
    test_lines();
    test_kept();
    test_whole_report();
    test_agent_journal();
    return CHECK_DONE("report_privacy tests passed");
}
