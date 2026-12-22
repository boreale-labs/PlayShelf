// util/from_playshelf over the kit's app_rename: Pulka takes over what it kept
// as PlayShelf, from a folder and a card another homebrew of that name writes
// in too. The calls that change the card go through this file's own, so that a
// start can be cut at each of them; its rename refuses to replace a file, as
// FAT's does. Each start is a process of its own, as the app's are.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <cerrno>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <fcntl.h>
#include <string>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

#include <aurore/extern/nlohmann/json.hpp>

#include "app_id.h"
#include "check.h"
#include "fs.hpp"
#include "temp_dir.hpp"
#include "util/from_playshelf.hpp"
#include "util/paths.hpp"
#include "util/secret_box.hpp"

namespace
{
constexpr int CUT = 42;   // the exit status of a start cut short
int s_cut_at  = 0;        // the change to stop at (0: none)
int s_changes = 0;

void change()
{
    if (s_cut_at && ++s_changes == s_cut_at) _exit(CUT);
}
}   // namespace

extern "C" int rename(const char* from, const char* to) noexcept
{
    change();
    struct stat st;
    if (stat(from, &st) == 0 && stat(to, &st) == 0) {
        errno = EEXIST;
        return -1;
    }
    return (int)syscall(SYS_renameat2, AT_FDCWD, from, AT_FDCWD, to, 0);
}
extern "C" int mkdir(const char* path, mode_t mode) noexcept
{
    change();
    return (int)syscall(SYS_mkdirat, AT_FDCWD, path, mode);
}
extern "C" int rmdir(const char* path) noexcept
{
    change();
    return (int)syscall(SYS_unlinkat, AT_FDCWD, path, AT_REMOVEDIR);
}
extern "C" int remove(const char* path) noexcept
{
    change();
    return (int)syscall(SYS_unlinkat, AT_FDCWD, path, 0);
}
extern "C" int fsync(int)
{
    change();
    return 0;
}

namespace
{
const std::string OLD = "./playshelf_data", NEW = "./pulka_data", SD = "./card";
const std::string TOKEN = "tok-very-secret-1", PEER = "peer-very-secret-2", GITHUB = "ghu_verysecret3";
// What the other Playshelf keeps in the same folder (its README).
const std::vector<std::string> FOREIGN = { "history.txt", "names.txt", "claims.txt", "adjust.txt", "titles.txt", "profile.txt",
                                           "sort.txt", "steamgriddb.txt", "steamgriddb_lookups.txt", "debug.log", "dump.txt",
                                           "art/a.png", "grids/a.png", "icons/a.jpg", "avatars/a.png" };
const secret_box::Key KEY = { 'k', 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };

std::string box(const char* id, const std::string& secret, uint8_t n) { return secret_box::seal_as(id, secret, KEY, { n }); }
std::string strange_box()
{
    secret_box::Key other = KEY;
    other[3] ^= 1;
    return secret_box::seal_as("playshelf", "another console's", other, { 9 });
}

// Files the app moves as they are.
const std::vector<std::pair<std::string, std::string>> PLAIN = {
    { "queue.json", R"({"schema":1,"jobs":[{"id":"a"}]})" },
    { "homebrew.json", R"({"schema":1,"installed":[]})" },
    { "placed.json", R"({"schema":1,"placed":[]})" },
    { "seen.json", R"({"schema":1,"servers":{}})" },
    { "news.json", R"({"schema":1,"new":{},"trend":{}})" },
    { "wishlist.txt", "schema=1\n0100000000010000\n" },
    { "not_interested.txt", "0100000000020000\n" },   // from before the schema
    { "rebuilt.txt", "schema=2\nof a later build\n" },
    { "compress.journal", "schema=1\nphase=writing\n" },
    { "homebrew.pkg", "PKG" },
    { "migrations.json", R"({"schema":1,"level":3,"version":"0.4.0"})" },
    { "saves/0100000000010000/2026-12-01_10-00_A.zip", "PK" },
    { "nlib/facts.json", "{}" },
    { "titledb/ab12/state.json", "{}" },
    { "homebrew-staging/x/y", "y" },
    { "sim_console/meta/a.bin", "m" },
    { "logs/sessions/session_1.txt", "one" },
    { "cache/prefetch/a", "a" },
};

const std::string THEME_OLD = "name = Mine\n# playshelf/dial/teal stays in a comment\nplayshelf/dial/teal = #fff\n"
                              "  image.playshelf/cover/placeholder = playshelf/cover.png\nbackground = #000";
const std::string THEME_NEW = "name = Mine\n# playshelf/dial/teal stays in a comment\npulka/dial/teal = #fff\n"
                              "  image.pulka/cover/placeholder = playshelf/cover.png\nbackground = #000";

void write_ours()
{
    fs::write(OLD + "/device.key", std::string(KEY.begin(), KEY.end()));
    fs::write(OLD + "/github_token", box("playshelf", GITHUB, 3));
    fs::write(OLD + "/config.json", R"({"schema":1,"zeta":[1,2],"language":"fr","theme_file":"./playshelf_data/themes/mine/theme.theme"})");
    fs::write(OLD + "/servers.json", R"({"schema":2,"servers":[{"id":"a1","later":true}],"device":"PlayShelf K7QM"})");
    fs::write(OLD + "/lantern.json", R"({"schema":1,"servers":{"a":{"token":")" + box("playshelf", TOKEN, 1) + R"("},"b":{"token":")" +
                                         strange_box() + R"("}}})");
    fs::write(OLD + "/peers.json", R"({"schema":1,"uid":"u","tls_key":")" + box("playshelf", PEER, 2) + R"("})");
    for (const auto& [name, text] : PLAIN) fs::write(OLD + "/" + name, text);
    fs::write(OLD + "/themes/mine/theme.theme", THEME_OLD);
    fs::write(OLD + "/themes/flat.theme", "name = Flat\n");
    fs::write(SD + "/config/boreale/apps/playshelf.conf", "schema=1\nname=PlayShelf\nlater=kept\n");
    fs::write(SD + "/config/boreale/apps/playguard.conf", "schema=1\nname=PlayGuard\n");
    fs::write(SD + "/config/boreale/notices/playshelf.json", "{}");
    fs::write(SD + "/config/sphaira/github/playshelf.json", R"({"name":"PlayShelf","url":"https://github.com/boreale-labs/PlayShelf"})");
    fs::write(SD + "/config/seedswap/config.ini", "dump_dirs=/Games\n");
    fs::write(SD + "/config/seedswap/config.ini.playshelf.bak", "first\n");
}
void write_foreign()
{
    for (const std::string& f : FOREIGN) fs::write(OLD + "/" + f, "theirs: " + f);
}

int start(const std::function<void()>& work)
{
    std::fflush(nullptr);
    const pid_t pid = fork();
    REQUIRE(pid >= 0);
    if (pid == 0) {
        const int before = *check_failures_();
        work();
        std::fflush(nullptr);
        _exit(*check_failures_() == before ? 0 : 1);
    }
    int status = 0;
    REQUIRE(waitpid(pid, &status, 0) == pid && WIFEXITED(status));
    if (WEXITSTATUS(status) != CUT) CHECK(WEXITSTATUS(status) == 0);
    return WEXITSTATUS(status);
}

// As source/main.cpp does.
app_rename::Report app_start(size_t* tidied, from_playshelf::Lines* lines = nullptr)
{
    app_rename::Report r = app_rename::run(from_playshelf::plan());
    *tidied = from_playshelf::tidy(paths::data_dir(), SD, lines);
    return r;
}

std::string opened(const std::string& file, const char* parent, const char* key)
{
    auto j = nlohmann::json::parse(fs::read(NEW + "/" + file), nullptr, false);
    if (!j.is_object()) return "<no json>";
    const std::string text = *parent ? j["servers"][parent][key].get<std::string>() : j[key].get<std::string>();
    return secret_box::open(text, KEY).value_or("<closed>");   // under the new id alone
}

void check_taken(bool shared)
{
    CHECK(fs::content_of(NEW + "/device.key") == std::string(KEY.begin(), KEY.end()));
    CHECK(secret_box::open(fs::read(NEW + "/github_token"), KEY) == GITHUB);
    CHECK(opened("lantern.json", "a", "token") == TOKEN);
    CHECK(opened("lantern.json", "b", "token") == "<closed>");
    CHECK(fs::read(NEW + "/lantern.json").find(strange_box()) != std::string::npos);   // left as it was
    CHECK(opened("peers.json", "", "tls_key") == PEER);
    for (const auto& [name, text] : PLAIN) CHECK(fs::content_of(NEW + "/" + name) == text);

    const std::string config = fs::read(NEW + "/config.json");
    auto j = nlohmann::json::parse(config, nullptr, false);
    CHECK(j["theme_file"] == "./pulka_data/themes/mine/theme.theme" && j["language"] == "fr" && j["zeta"].size() == 2);
    CHECK(config.find("schema") < config.find("zeta") && config.find("zeta") < config.find("language"));
    CHECK(fs::exists(j["theme_file"].get<std::string>()));
    j = nlohmann::json::parse(fs::read(NEW + "/servers.json"), nullptr, false);
    CHECK(j["device"] == "Pulka K7QM" && j["servers"][0]["later"] == true);
    CHECK(fs::content_of(NEW + "/themes/mine/theme.theme") == THEME_NEW);
    CHECK(fs::content_of(NEW + "/themes/flat.theme") == "name = Flat\n");

    CHECK(!fs::exists(SD + "/config/boreale/apps/playshelf.conf") && !fs::exists(SD + "/config/boreale/notices/playshelf.json"));
    CHECK(fs::content_of(SD + "/config/boreale/apps/pulka.conf").find("later=kept") != std::string::npos);
    CHECK(fs::exists(SD + "/config/boreale/apps/playguard.conf"));
    CHECK(!fs::exists(SD + "/config/sphaira/github/playshelf.json"));
    CHECK(!fs::exists(SD + "/config/seedswap/config.ini.playshelf.bak"));
    CHECK(fs::content_of(SD + "/config/seedswap/config.ini.pulka.bak") == "first\n");
    CHECK(fs::content_of(SD + "/config/seedswap/config.ini") == "dump_dirs=/Games\n");

    if (!shared) {
        CHECK(!fs::exists(OLD));
        return;
    }
    for (const std::string& f : FOREIGN) CHECK(fs::content_of(OLD + "/" + f) == "theirs: " + f);
    size_t files = 0;   // and nothing but theirs
    for (const auto& e : std::filesystem::recursive_directory_iterator(OLD)) files += e.is_regular_file();
    CHECK(files == FOREIGN.size());
}

void whole(bool shared)
{
    TempDir dir("from_playshelf", TempDir::Enter);
    write_ours();
    if (shared) write_foreign();
    start([]() {
        size_t                tidied = 0;
        from_playshelf::Lines lines;
        const auto            r = app_start(&tidied, &lines);
        CHECK(r.state == app_rename::State::Done && r.failed.empty() && r.foreign.empty() && r.kept.empty());
        CHECK(r.resealed == 3 && r.unreadable == 1);
        CHECK(tidied == 7);
        for (const auto& [level, line] : r.lines) lines.emplace_back(level, line);
        for (const auto& [level, line] : lines)
            for (const std::string& s : { TOKEN, PEER, GITHUB, std::string("v1:") }) CHECK(line.find(s) == std::string::npos);
    });
    check_taken(shared);
    // The second start finds nothing to do.
    start([]() {
        size_t     tidied = 0;
        const auto r = app_start(&tidied);
        CHECK(r.state == app_rename::State::Nothing && r.moved == 0 && r.resealed == 0 && tidied == 0);
    });
    check_taken(shared);
}

// Cut at each change of the card, then started again.
void cuts()
{
    int cut = 1;
    for (;; cut++) {
        TempDir dir("from_playshelf_cut", TempDir::Enter);
        write_ours();
        write_foreign();
        const int status = start([cut]() {
            s_cut_at = cut;
            size_t tidied = 0;
            app_start(&tidied);
        });
        start([]() {
            size_t     tidied = 0;
            const auto r = app_start(&tidied);
            CHECK(r.state == app_rename::State::Done || r.state == app_rename::State::Nothing);
        });
        check_taken(true);
        if (status != CUT) break;
    }
    CHECK(cut > 60);
}

// The app was started under its new name first: nothing of it is written over.
void both()
{
    TempDir dir("from_playshelf_both", TempDir::Enter);
    write_ours();
    fs::write(NEW + "/config.json", R"({"schema":1,"language":"de"})");
    fs::write(SD + "/config/boreale/apps/pulka.conf", "schema=1\nname=Pulka\n");
    fs::write(SD + "/config/seedswap/config.ini.pulka.bak", "newer\n");
    start([]() {
        size_t     tidied = 0;
        const auto r = app_start(&tidied);
        CHECK(r.state == app_rename::State::Done && r.kept == std::vector<std::string>{ "config.json" });
    });
    CHECK(fs::content_of(NEW + "/config.json") == R"({"schema":1,"language":"de"})");
    CHECK(fs::content_of(OLD + "/config.json").find("\"fr\"") != std::string::npos);
    CHECK(opened("lantern.json", "a", "token") == TOKEN);
    CHECK(fs::content_of(SD + "/config/boreale/apps/pulka.conf") == "schema=1\nname=Pulka\n");
    CHECK(!fs::exists(SD + "/config/boreale/apps/playshelf.conf"));
    CHECK(fs::content_of(SD + "/config/seedswap/config.ini.pulka.bak") == "newer\n");
}

// The other app alone on the card, with files that carry our names.
void theirs_alone()
{
    TempDir dir("from_playshelf_theirs", TempDir::Enter);
    write_foreign();
    fs::write(OLD + "/config.json", R"({"sort":"name"})");
    fs::write(OLD + "/wishlist.txt", "a game I would like\n");
    fs::write(SD + "/config/sphaira/github/playshelf.json", R"({"url":"https://github.com/dwaerrn/PlayshelfNX"})");
    start([]() {
        size_t     tidied = 0;
        const auto r = app_start(&tidied);
        CHECK(r.state == app_rename::State::Nothing && r.moved == 0 && r.foreign.size() == 2 && tidied == 0);
    });
    for (const std::string& f : FOREIGN) CHECK(fs::content_of(OLD + "/" + f) == "theirs: " + f);
    CHECK(fs::content_of(OLD + "/config.json") == R"({"sort":"name"})" && fs::exists(OLD + "/wishlist.txt"));
    CHECK(fs::exists(SD + "/config/sphaira/github/playshelf.json"));
}

// A name the user typed, a preset of Aurore's: not the earlier name.
void typed()
{
    TempDir dir("from_playshelf_typed", TempDir::Enter);
    const std::string servers = R"({"schema":2,"device":"PlayShelf salon"})", config = R"({"theme_file":"@res/themes/ocean.theme"})";
    fs::write(NEW + "/servers.json", servers);
    fs::write(NEW + "/config.json", config);
    CHECK(from_playshelf::tidy(NEW, SD, nullptr) == 0);
    CHECK(fs::content_of(NEW + "/servers.json") == servers && fs::content_of(NEW + "/config.json") == config);
}

// An .nro of `name` and `author`: a header, a program, the assets.
std::string nro(const std::string& name, const std::string& author)
{
    const auto put = [](std::string& s, size_t at, uint32_t v) {
        for (int i = 0; i < 4; i++) s[at + (size_t)i] = (char)(v >> (8 * i));
    };
    std::string program(0x100, '\0'), assets(0x38, '\0'), nacp(0x4000, '\0');
    program.replace(0x10, 4, "NRO0");
    put(program, 0x18, (uint32_t)program.size());
    assets.replace(0, 4, "ASET");
    put(assets, 0x18, (uint32_t)assets.size());
    put(assets, 0x20, (uint32_t)nacp.size());
    for (size_t at = 0; at < 0x3000; at += 0x300) nacp.replace(at, name.size(), name).replace(at + 0x200, author.size(), author);
    return program + assets + nacp;
}

void app_file()
{
    const std::string at = SD + "/switch/playshelf/playshelf.nro", self = "/switch/pulka/pulka.nro";
    const std::string ours = nro("PlayShelf", "JigSawFr");
    {
        TempDir dir("from_playshelf_nro", TempDir::Enter);
        fs::write(SD + self, nro("Pulka", "JigSawFr"));
        fs::write(at, ours);
        fs::write(at + ".previous", ours);
        fs::write(SD + "/switch/playshelf/LICENSE.txt", "GPL");
        CHECK(from_playshelf::is_our_nro(at) && !from_playshelf::is_our_nro(SD + self));
        CHECK(from_playshelf::remove_app(SD, "", nullptr) == 0 && fs::exists(at));   // not started from the card
        CHECK(from_playshelf::remove_app(SD, "/switch/gone.nro", nullptr) == 0 && fs::exists(at));
        CHECK(from_playshelf::remove_app(SD, "/switch/playshelf/playshelf.nro", nullptr) == 1 && fs::exists(at));   // the running one
        fs::write(at + ".previous", ours);
        CHECK(from_playshelf::remove_app(SD, self, nullptr) == 3);
        CHECK(!fs::exists(SD + "/switch/playshelf") && fs::exists(SD + self));
        CHECK(from_playshelf::remove_app(SD, self, nullptr) == 0);
    }
    // The other app's, one of a like name, a file cut short: they stay.
    for (const std::string& other : { nro("Playshelf", "dwaerrn"), nro("PlayShelf", "dwaerrn"), nro("PlayShelf 2", "JigSawFr"),
                                      nro("", ""), ours.substr(0, 0x120), ours.substr(0, 0x1000), std::string("NRO0"), std::string() }) {
        TempDir dir("from_playshelf_nro", TempDir::Enter);
        fs::write(SD + self, "x");
        fs::write(at, other);
        fs::write(SD + "/switch/playshelf/LICENSE.txt", "theirs");
        CHECK(from_playshelf::remove_app(SD, self, nullptr) == 0);
        CHECK(fs::content_of(at) == other && fs::exists(SD + "/switch/playshelf/LICENSE.txt"));
    }
}
}   // namespace

int main()
{
    whole(false);
    whole(true);
    cuts();
    both();
    theirs_alone();
    typed();
    app_file();
    CHECK_DONE("from_playshelf");
}
