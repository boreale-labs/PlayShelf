// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/report_privacy_logic.hpp"

#include <algorithm>
#include <iterator>
#include <string_view>
#include <utility>

#include <aurore/extern/nlohmann/json.hpp>

#include "homebrew/open_source.hpp"
#include "util/config.hpp"

namespace report_privacy
{

namespace
{
using std::string_view;
constexpr size_t npos = string_view::npos;
constexpr size_t USER_TAG = 16;   // local_backups::user_tag

// The sites Pulka and the kit ask by themselves: they name nobody.
constexpr string_view PUBLIC[] = {
    "github.com", "githubusercontent.com", "nlib.cc", "ghostland.at", "jsdelivr.net", "wsrv.nl", "boreale.dev",
    "fortheusers.org", "nintendo.com", "nintendo.net", "ko-fi.com", "gnu.org",
};

// Words the journal and the reports use: a server named so is not replaced.
constexpr string_view COMMON[] = {
    "pulka", "playguard", "lantern", "ownfoil", "cyberfoil", "sphaira", "boreale", "atlas", "github", "server",
    "servers", "serveur", "switch", "nintendo", "console", "home", "library", "catalogue", "games", "nas", "local",
    "lan", "wan", "test", "main", "default",
};

// What comes just before a host in curl's messages and the kit's "net" lines.
constexpr string_view BEFORE_HOST[] = {
    "resolve host: ", "resolve host '", "resolve: ", "connect to ", "host name '", "GET ", "HEAD ", "POST ", "PUT ", "PATCH ", "DELETE ",
};

// ASCII only, whatever the locale.
bool digit(char c) { return c >= '0' && c <= '9'; }
char lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c; }
bool alpha(char c) { return lower(c) >= 'a' && lower(c) <= 'z'; }
bool alnum(char c) { return digit(c) || alpha(c); }
bool host_char(char c) { return alnum(c) || c == '-' || c == '.' || c == '_'; }
bool ends_address(char c) { return (unsigned char)c <= ' ' || string_view("\"'<>()[]{},;\\").contains(c); }

std::string lowered(string_view s)
{
    std::string out(s);
    std::ranges::transform(out, out.begin(), lower);
    return out;
}

template <class Ok> size_t run(string_view s, Ok ok)
{
    return (size_t)(std::ranges::find_if_not(s, ok) - s.begin());
}

struct Address
{
    std::string label;   // "nas.example.org:8443/shop", no scheme, no user, no slash at the end
    std::string host;    // "nas.example.org", an IPv6 address without its brackets
};

Address address_of(string_view url)
{
    if (const size_t scheme = url.find("://"); scheme != npos) url.remove_prefix(scheme + 3);
    if (const size_t at = url.substr(0, url.find_first_of("/?#")).rfind('@'); at != npos) url.remove_prefix(at + 1);
    while (url.ends_with('/')) url.remove_suffix(1);
    const string_view authority = url.substr(0, url.find_first_of("/?#"));
    const string_view host = authority.starts_with('[') ? authority.substr(1, authority.find(']') - 1) : authority.substr(0, authority.find(':'));
    return { std::string(url), std::string(host) };
}

// A host of one label, which may be a word like any other.
bool one_label(string_view host) { return !host.empty() && host.find_first_of(".:") == npos; }

bool is_public(string_view host)
{
    const std::string name = lowered(host);
    return std::ranges::any_of(PUBLIC, [&name](string_view site) {
        return name == site || (name.size() > site.size() && name.ends_with(site) && name[name.size() - site.size() - 1] == '.');
    });
}

// "name.tld", not a version, a number or a sentence's end.
bool looks_like_host(string_view name)
{
    const size_t dot = name.rfind('.');
    return dot != npos && dot > 0 && name.size() - dot > 2 && std::ranges::all_of(name.substr(dot + 1), alpha);
}

std::string mark(const char* what, size_t index) { return "<" + std::string(what) + "-" + std::to_string(index + 1) + ">"; }

void add(std::vector<privacy::Word>& out, std::string value, const std::string& mark)
{
    if (!value.empty()) out.push_back({ std::move(value), mark });
}

// An address: whole when it has a path (a secret one may be in it), up to its
// last "/" for what is beside it, and its host alone unless it is a public one
// (a list on GitHub names its owner, GitHub does not).
void add_address(std::vector<privacy::Word>& out, const std::string& url, const std::string& mark)
{
    const Address a = address_of(url);
    if (a.host.empty()) return;
    const size_t path = a.label.find_first_of("/?#");
    if (path != npos) {
        add(out, a.label, mark);
        const std::string plain = a.label.substr(0, a.label.find_first_of("?#"));
        add(out, plain, mark);
        if (const size_t slash = plain.rfind('/'); slash != npos && slash > path) add(out, plain.substr(0, slash), mark);
    }
    if (!one_label(a.host) && !is_public(a.host)) add(out, a.host, mark);
}

std::vector<std::string> own_sources(const Known& known)
{
    std::vector<std::string> out;
    for (const std::string& s : known.sources)
        if (std::ranges::find(config::DEFAULT_TITLE_SOURCES, s) == std::end(config::DEFAULT_TITLE_SOURCES)) out.push_back(s);
    return out;
}

using Hosts = std::vector<std::pair<std::string, std::string>>;   // lower case, its mark

// The hosts of one label words() left.
Hosts short_hosts(const Known& known)
{
    Hosts out;
    const auto take = [&out](const std::string& url, const std::string& mark) {
        const std::string host = lowered(address_of(url).host);
        if (one_label(host)) out.emplace_back(host, mark);
    };
    for (size_t i = 0; i < known.servers.size(); i++) {
        take(known.servers[i].lan_url, mark("server", i));
        take(known.servers[i].wan_url, mark("server", i));
    }
    const std::vector<std::string> sources = own_sources(known);
    for (size_t i = 0; i < sources.size(); i++) take(sources[i], mark("source", i));
    return out;
}

// After "://", or after the "<login>@" the kit left there.
bool after_scheme(string_view before)
{
    if (constexpr string_view LOGIN = "<login>@"; before.ends_with(LOGIN)) before.remove_suffix(LOGIN.size());
    return before.ends_with("://");
}

// The length of ":<port>" at the start of `rest`, 0 when there is none.
size_t port_size(string_view rest)
{
    if (!rest.starts_with(':')) return 0;
    const size_t digits = run(rest.substr(1), digit);
    return digits ? digits + 1 : 0;
}

// The rest of an address, from its path: up to a space, a quote, a bracket;
// the point or colon of the sentence is not in it.
size_t tail_size(string_view rest)
{
    size_t size = run(rest, [](char c) { return !ends_address(c); });
    while (size && string_view(".:!").contains(rest[size - 1])) size--;
    return size;
}

// A mark of an address at the start of `rest` ("<server-1>"), 0 when none.
size_t mark_size(string_view rest)
{
    if (!rest.starts_with('<')) return 0;
    const size_t name = run(rest.substr(1), [](char c) { return digit(c) || c == '-' || (c >= 'a' && c <= 'z'); });
    return name && name + 1 < rest.size() && rest[name + 1] == '>' ? name + 2 : 0;
}

// `size` characters replaced by `text`; none when `size` is 0.
struct Hit
{
    size_t      size = 0;
    std::string text{};
};

Hit host_at(string_view rest, string_view before, const Hosts& hosts)
{
    if (!alnum(rest[0]) || (!before.empty() && (host_char(before.back()) || (before.back() == '@' && !after_scheme(before))))) return {};
    const bool in_url = after_scheme(before);
    if (!in_url && before.ends_with('/')) return {};   // a folder of a path
    string_view name = rest.substr(0, run(rest, host_char));
    while (name.ends_with('.')) name.remove_suffix(1);
    const string_view after = rest.substr(name.size());
    const size_t      port = port_size(after);
    const bool        path = after.substr(port).starts_with('/');
    const bool        said = std::ranges::any_of(BEFORE_HOST, [before](string_view w) { return before.ends_with(w); });
    if (one_label(name)) {
        const auto known = std::ranges::find(hosts, lowered(name), &Hosts::value_type::first);
        if (known != hosts.end() && (in_url || said || path || port)) return { name.size(), known->second };
        if (!in_url) return {};
    } else if (!in_url && !(looks_like_host(name) && (path || said))) {
        return {};
    }
    if (is_public(name)) return {};
    const size_t tail = after.size() > port && string_view("/?#").contains(after[port]) ? tail_size(after.substr(port)) : 0;
    return { name.size() + port + tail, tail > 1 ? "<server>/..." : "<server>" };
}

// "_0123456789abcdef.zip": the tag of a user of the console, made of their uid.
Hit user_tag_at(string_view rest, string_view before)
{
    if (!before.ends_with('_')) return {};
    const size_t size = run(rest, [](char c) { return digit(c) || (lower(c) >= 'a' && lower(c) <= 'f'); });
    return size == USER_TAG && rest.substr(size).starts_with(".zip") ? Hit{ size, "<id>" } : Hit{};
}

// What follows the mark of an address: its port kept; its path too for a server
// known, not for an address the kit's rules found; what follows "?" or "#" never.
size_t copy_path(string_view mark, string_view rest, std::string& out)
{
    const bool known = mark.starts_with("<server-") || mark.starts_with("<source-") || mark.starts_with("<time-");
    if (!known && mark != "<lan-ip>" && mark != "<lan-host>" && mark != "<ip>") return 0;
    const size_t port = port_size(rest);
    const size_t size = port + tail_size(rest.substr(port));
    if (size < port + 2 || !string_view("/?#").contains(rest[port])) return 0;
    if (!known) {
        out += rest.substr(0, port);
        out += "/...";
        return size;
    }
    const string_view whole = rest.substr(0, size);
    const size_t      query = whole.find_first_of("?#");
    out += whole.substr(0, query);
    if (query != npos) out += "?...";
    return size;
}

void strings_of(const nlohmann::json& root, const char* key, std::vector<std::string>& out)
{
    const auto list = root.find(key);
    if (list == root.end() || !list->is_array()) return;
    for (const nlohmann::json& s : *list)
        if (s.is_string()) out.push_back(s.get<std::string>());
}
}   // namespace

void read_config(const std::string& text, Known& known)
{
    const nlohmann::json root = nlohmann::json::parse(text, nullptr, false);
    if (!root.is_object()) return;
    strings_of(root, "title_sources", known.sources);
    strings_of(root, "custom_servers", known.time_servers);
}

void read_homebrew_sources(const std::string& text, Known& known)
{
    const nlohmann::json root = nlohmann::json::parse(text, nullptr, false);
    if (!root.is_object()) return;
    const auto list = root.find("sources");
    if (list == root.end() || !list->is_array()) return;
    for (const nlohmann::json& one : *list) {
        if (!one.is_object()) continue;
        const auto said = [&one](const char* key) {
            const auto it = one.find(key);
            return it != one.end() && it->is_string() ? it->get<std::string>() : std::string();
        };
        const std::string address = said("address");
        if (address.empty() || address == open_source::BIVOUAC) continue;
        known.sources.push_back(address);
        known.source_names.push_back(said("name"));
    }
}

std::vector<privacy::Word> words(const Known& known)
{
    std::vector<privacy::Word> out;
    for (size_t i = 0; i < known.servers.size(); i++) {
        const lantern_kit::Server& s = known.servers[i];
        const std::string      as = mark("server", i);
        add_address(out, s.lan_url, as);
        add_address(out, s.wan_url, as);
        add(out, s.uid, as);
        add(out, s.id, as);
        if (s.name.size() > 2 && std::ranges::find(COMMON, lowered(s.name)) == std::end(COMMON)) add(out, s.name, as);
    }
    const std::vector<std::string> sources = own_sources(known);
    for (size_t i = 0; i < sources.size(); i++) add_address(out, sources[i], mark("source", i));
    for (const std::string& name : known.source_names)
        if (name.size() > 2 && std::ranges::find(COMMON, lowered(name)) == std::end(COMMON)) add(out, name, "<source>");
    for (size_t i = 0; i < known.time_servers.size(); i++)
        if (!one_label(known.time_servers[i])) add(out, known.time_servers[i], mark("time", i));
    add(out, known.peer_uid, "<id>");
    for (size_t i = 0; i < known.pinned_uids.size(); i++) add(out, known.pinned_uids[i], mark("console", i));
    return out;
}

std::string hide_addresses(const std::string& text, const Known& known)
{
    const Hosts       hosts = short_hosts(known);
    const string_view all = text;
    std::string       out;
    out.reserve(text.size());
    for (size_t at = 0; at < all.size();) {
        const string_view rest = all.substr(at), before = all.substr(0, at);
        if (const size_t size = mark_size(rest)) {
            out += rest.substr(0, size);
            at += size;
            at += copy_path(rest.substr(0, size), all.substr(at), out);
            continue;
        }
        Hit hit = user_tag_at(rest, before);
        if (!hit.size) hit = host_at(rest, before, hosts);
        if (hit.size) {
            out += hit.text;
            at += hit.size;
            at += copy_path(hit.text, all.substr(at), out);
            continue;
        }
        const size_t size = std::max<size_t>(run(rest, alnum), 1);
        out += rest.substr(0, size);
        at += size;
    }
    return out;
}

}   // namespace report_privacy
