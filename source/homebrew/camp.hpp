// camp — the homebrew a visitor of Bivouac keeps in "My camp", passed between
// a phone and this console ("A camp" in docs/interoperability.md of
// boreale-labs/Bivouac). To the phone: a link of what is installed, shown as a
// QR code; what follows its # is sent to no server. From the phone: the link
// that tells it where this console waits, then the one request it answers
// (homebrew/camp_server listens).
//
// That request comes from the network, so anybody there could have sent it:
// what does not have the exact shape is refused whole, and what is kept of one
// that has it is a list of ids, nothing else. Plain C++, no network:
// host-tested (tests/camp) and fuzzed.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace camp
{

constexpr size_t LINK_MOST = 1270;          // a QR code a phone reads easily
constexpr size_t LINE_MOST = 8 << 10;       // the request's first line
constexpr size_t REQUEST_MOST = 24 << 10;   // with its headers
constexpr size_t CODE_LEAST = 8, CODE_MOST = 64;

struct Link
{
    std::string url;
    size_t      carried = 0;   // of the ids given, the first ones
};
// `home`: Bivouac's site; `language`: one of its own ("" English); `console`: "switch".
Link link_of(const std::string& home, const std::string& language, const std::string& console, const std::vector<std::string>& ids);
// Where the phone sends its camp; "" when Bivouac would refuse the address, the port or the code.
std::string waiting_at(const std::string& home, const std::string& language, const std::string& address, uint16_t port, const std::string& code);

// 10., 172.16. to 172.31. and 192.168., as four plain numbers.
bool private_address(const std::string& address);
bool is_code(std::string_view code);
// A letter, a digit, "-" or "_" for each byte: 24 random ones make a code nobody guesses.
std::string code_of(std::span<const uint8_t> random);

struct Asked
{
    std::vector<std::string> ids;           // this console's, each once, in their order
    size_t                   refused = 0;   // names in its list that are no id
};
// Of a whole request, its headers included: nullopt unless it is
// "GET /<code>?<console>=<id>,<id>&<other console>=… HTTP/1.x" with this very code.
std::optional<Asked> read(std::string_view request, std::string_view code, const std::string& console);
// Whether what came so far may still become a request like that one: a browser
// that tries TLS first, or a long line, is not waited for.
bool may_become(std::string_view request);

// The page that answers the phone, whole with its headers: a title, a line, the ids received.
std::string page(const std::string& language, const std::string& title, const std::string& text, const std::vector<std::string>& ids);
// What everything else gets: that nothing is here.
std::string nothing();

}   // namespace camp
