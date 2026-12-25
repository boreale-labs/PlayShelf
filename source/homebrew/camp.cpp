// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "homebrew/camp.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>

#include "homebrew/open_source.hpp"

namespace camp
{

namespace
{
constexpr std::string_view GET = "GET /", ENDS = "\r\n";

// "https://…/Bivouac/fr/camp/#"
std::string camp_at(const std::string& home, const std::string& language)
{
    std::string url = home;
    if (!url.ends_with('/')) url += '/';
    // The site's folders are in small letters: "pt-BR" is under pt-br/
    for (const unsigned char c : language) url += (char)std::tolower(c);
    if (!language.empty()) url += '/';
    return url + "camp/#";
}

// The two compared whole, however soon they differ.
bool same(std::string_view a, std::string_view b)
{
    if (a.size() != b.size()) return false;
    unsigned char other = 0;
    for (size_t i = 0; i < a.size(); i++) other |= (unsigned char)(a[i] ^ b[i]);
    return other == 0;
}

// `text` up to `mark`, taken off it with the mark; all of it without one.
std::string_view cut(std::string_view& text, char mark)
{
    const size_t           at = text.find(mark);
    const std::string_view part = text.substr(0, at);
    text = at == std::string_view::npos ? std::string_view() : text.substr(at + 1);
    return part;
}

std::string escaped(const std::string& text)
{
    std::string out;
    for (const char c : text) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        default: out += c;
        }
    }
    return out;
}

std::string answer(const char* status, const std::string& body)
{
    return std::string("HTTP/1.1 ") + status +
           "\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: " + std::to_string(body.size()) +
           "\r\nContent-Security-Policy: default-src 'none'; style-src 'unsafe-inline'; img-src data:"
           "\r\nX-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n" + body;
}
}   // namespace

Link link_of(const std::string& home, const std::string& language, const std::string& console, const std::vector<std::string>& ids)
{
    Link out;
    out.url = camp_at(home, language) + console + "=";
    for (const std::string& id : ids) {
        const size_t more = id.size() + (out.carried ? 1 : 0);
        if (out.url.size() + more > LINK_MOST) break;
        if (out.carried++) out.url += ',';
        out.url += id;
    }
    return out;
}

std::string waiting_at(const std::string& home, const std::string& language, const std::string& address, uint16_t port, const std::string& code)
{
    if (!private_address(address) || port < 1024 || !is_code(code)) return "";
    return camp_at(home, language) + "to=" + address + ":" + std::to_string(port) + "/" + code;
}

bool private_address(const std::string& address)
{
    int              part[4] = {};
    std::string_view left = address;
    if (std::ranges::count(address, '.') != 3) return false;
    for (int& value : part) {
        const std::string_view text = cut(left, '.');
        const auto [end, wrong] = std::from_chars(text.data(), text.data() + text.size(), value);
        if (text.empty() || wrong != std::errc() || end != text.data() + text.size() || value < 0 || value > 255 || std::to_string(value) != text) return false;
    }
    return part[0] == 10 || (part[0] == 172 && part[1] >= 16 && part[1] <= 31) || (part[0] == 192 && part[1] == 168);
}

bool is_code(std::string_view code)
{
    return code.size() >= CODE_LEAST && code.size() <= CODE_MOST &&
           std::ranges::all_of(code, [](unsigned char c) { return (c < 128 && std::isalnum(c)) || c == '-' || c == '_'; });
}

std::string code_of(std::span<const uint8_t> random)
{
    constexpr std::string_view LETTERS = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string                out;
    for (const uint8_t byte : random) out += LETTERS[byte % LETTERS.size()];
    return out;
}

std::optional<Asked> read(std::string_view request, std::string_view code, const std::string& console)
{
    if (!is_code(code) || request.size() > REQUEST_MOST) return std::nullopt;
    const size_t end = request.find(ENDS);
    if (end == std::string_view::npos || end > LINE_MOST) return std::nullopt;
    std::string_view line = request.substr(0, end);
    if (!line.starts_with(GET)) return std::nullopt;
    line.remove_prefix(GET.size());
    const std::string_view target = cut(line, ' ');
    if (line != "HTTP/1.1" && line != "HTTP/1.0") return std::nullopt;
    if (!std::ranges::all_of(target, [](unsigned char c) { return c > ' ' && c < 127; })) return std::nullopt;
    std::string_view query = target;
    if (!same(cut(query, '?'), code)) return std::nullopt;

    Asked out;
    while (!query.empty()) {
        std::string_view list = cut(query, '&');
        if (cut(list, '=') != console) continue;   // another console's
        while (!list.empty()) {
            std::string id(cut(list, ','));
            if (!open_source::is_id(id)) out.refused++;
            else if (!std::ranges::contains(out.ids, id)) out.ids.push_back(std::move(id));
        }
    }
    return out;
}

bool may_become(std::string_view request)
{
    if (request.size() > REQUEST_MOST) return false;
    if (request.substr(0, GET.size()) != GET.substr(0, request.size())) return false;
    return request.find(ENDS) != std::string_view::npos || request.size() <= LINE_MOST + 1;
}

std::string page(const std::string& language, const std::string& title, const std::string& text, const std::vector<std::string>& ids)
{
    // The browser asks for no icon: nothing listens any more
    std::string body = "<!doctype html><html lang=\"" + escaped(language) +
                       "\"><meta charset=utf-8><meta name=viewport content=\"width=device-width,initial-scale=1\"><meta name=referrer content=no-referrer>"
                       "<link rel=icon href=\"data:,\"><title>Pulka</title><style>:root{color-scheme:light dark}"
                       "body{font:18px/1.5 system-ui,sans-serif;max-width:34rem;margin:12vh auto 3rem;padding:0 1.5rem}"
                       "h1{font-size:1.7rem;line-height:1.25}ul{padding-left:1.2rem;overflow-wrap:anywhere}</style><h1>" +
                       escaped(title) + "</h1><p>" + escaped(text) + "</p>";
    if (!ids.empty()) {
        body += "<ul>";
        for (const std::string& id : ids) body += "<li>" + escaped(id) + "</li>";
        body += "</ul>";
    }
    return answer("200 OK", body + "</html>");
}

std::string nothing()
{
    return answer("404 Not Found", "");
}

}   // namespace camp
