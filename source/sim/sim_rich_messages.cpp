// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "sim/sim_rich_messages.hpp"

#include <cstdio>
#include <string_view>
#include <utility>

#include "sim/sim_demo.hpp"
#include "util/paths.hpp"
#include "util/sha256.hpp"

namespace sim_lantern::rich
{
namespace
{
using nlohmann::json;

constexpr const char* GAME = "0100DE0000040000";   // Tiny Harbour (tools/web_demo_games.json), and its banner
constexpr long        HOUR = 3600, DAY = 24 * HOUR;

std::string stamp(std::time_t t)
{
    char out[32];
    std::strftime(out, sizeof out, "%Y-%m-%dT%H:%M:00Z", std::gmtime(&t));
    return out;
}

const std::string& banner()
{
    static const std::string bytes = [] {
        std::string out;
        if (!paths::read_file(sim_demo::dir() + "/nlib/" + GAME + "/banner.jpg", out)) out.clear();
        return out;
    }();
    return bytes;
}

std::string sha_of(const std::string& bytes)
{
    Sha256 sum;
    sum.update(bytes);
    return sum.hex();
}

json run(const char* text, bool bold = false)
{
    json r = { { "text", text } };
    if (bold) r["bold"] = true;
    return r;
}
json heading(const char* text) { return { { "kind", "heading" }, { "runs", json::array({ run(text) }) } }; }
json paragraph(std::vector<json> runs) { return { { "kind", "paragraph" }, { "runs", std::move(runs) } }; }
json list(const std::vector<const char*>& items)
{
    json all = json::array();
    for (const char* text : items) all.push_back(json::object({ { "runs", json::array({ run(text) }) } }));
    return { { "kind", "list" }, { "items", all } };
}

// The body an older client shows: the blocks' text, as § 5.9 writes it.
std::string plain(const json& rich)
{
    std::string out;
    const auto  words = [&](const json& runs) {
        for (const json& r : runs) out += r["text"].get<std::string>();
    };
    for (const json& block : rich) {
        if (!out.empty()) out += "\n\n";
        if (block["kind"] != "list") {
            words(block["runs"]);
            continue;
        }
        bool first = true;
        for (const json& item : block["items"]) {
            out += std::exchange(first, false) ? "- " : "\n- ";
            words(item["runs"]);
        }
    }
    return out;
}

json written(const char* id, const char* level, const char* display, std::time_t when, const json& rich, const json& actions = json::array())
{
    json m = { { "id", id }, { "from", "server" }, { "announcement", true }, { "level", level }, { "author", "Camille" }, { "created", stamp(when) },
               { "expires", stamp(when + 14 * DAY) }, { "body", plain(rich) }, { "rich", rich }, { "display", display } };
    if (!actions.empty()) m["actions"] = actions;
    return m;
}
}   // namespace

std::vector<json> messages(std::time_t now)
{
    json brief = written("m_10", "info", "brief", now - 9 * HOUR, json::array({ paragraph({ run("Two puzzle games came in this week, small ones.") }) }));
    json important = written("m_11", "important", "banner", now - 5 * HOUR,
                             { heading("The shelf is off on Thursday evening"),
                               paragraph({ run("A new disk goes in. It is back on Friday morning, and nothing of yours moves.") }) },
                             { { { "kind", "open_screen" }, { "screen", "updates" } },
                               { { "kind", "open_homebrew" }, { "platform", "switch" }, { "homebrew", "org.example.lamplight" }, { "name", "Lamplight" } } });
    json poster = written("m_12", "info", "poster", now - HOUR,
                          { heading("Harbour night this Saturday"),
                            paragraph({ run("The shelf stays open until "), run("11 p.m.", true), run(" for everyone who sails with us in Tiny Harbour.") }),
                            list({ "Bring the harbour you are proud of", "Friends and family are welcome" }) },
                          { { { "kind", "get_title" }, { "platform", "switch" }, { "title_id", GAME }, { "name", "Tiny Harbour" } },
                            { { "kind", "link" }, { "url", "https://shelf.example.org/saturday" }, { "label", "The programme" } },
                            { { "kind", "answer" },
                              { "choices", { { { "id", "yes" }, { "label", "I will be there" } }, { { "id", "no" }, { "label", "Not this time" } } } } } });
    if (!banner().empty()) {
        const std::string sha = sha_of(banner());
        poster["image"] = { { "url", std::string(sim_demo::DEMO_ORIGIN) + "/api/lantern/v1/messages/images/" + sha }, { "sha256", sha }, { "type", "image/jpeg" },
                            { "width", 854 }, { "height", 480 }, { "size", banner().size() } };
    }
    return { brief, important, poster };
}

json limits()
{
    return { { "message_levels", { "quiet", "info", "important" } }, { "message_displays", { "list", "brief", "banner", "poster" } },
             { "message_actions", { "open_title", "open_homebrew", "get_title", "open_screen", "answer", "link" } }, { "message_rich", 64 },
             { "message_image", 524288 }, { "message_views", true } };
}

std::string picture(const std::string& sha256) { return !banner().empty() && sha_of(banner()) == sha256 ? banner() : ""; }

}   // namespace sim_lantern::rich
