// install/relay_source.cpp: a package read from one supply, then from another at the byte where the first failed,
// wherever that is; a read in memory whole from one alone; the stops that are not failures; a content that does not
// match read again from one supply alone, and the one whose bytes were wrong left.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "install/relay_source.hpp"

#include <algorithm>
#include <memory>

using namespace install;

namespace
{
using Bytes = std::vector<uint8_t>;
constexpr uint64_t SIZE = 10'000;

Bytes body()
{
    Bytes b(SIZE);
    for (size_t i = 0; i < b.size(); i++) b[i] = (uint8_t)(i * 7 + (i >> 8));
    return b;
}

// What a supply did, kept once it is gone.
struct Seen
{
    std::vector<std::pair<uint64_t, uint64_t>> asked;   // offset, length
};

// A package in memory whose supply is lost at a byte, or whose bytes are wrong from one on.
struct Shelf : Source
{
    Bytes                 data = body();
    uint64_t              lost_at = UINT64_MAX;
    std::string           why = "transport: the TLS connection broke, or timed out";
    std::shared_ptr<Seen> seen = std::make_shared<Seen>();

    uint64_t size() const override { return SIZE; }
    Done     read(uint64_t offset, uint8_t* out, size_t n) override
    {
        size_t at = 0;
        return this->stream(offset, n, [&](const uint8_t* d, size_t k) {
            std::copy(d, d + k, out + at);
            at += k;
            return true;
        });
    }
    Done stream(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink) override
    {
        seen->asked.emplace_back(offset, length);
        while (length) {
            uint64_t n = std::min<uint64_t>(length, 333);
            if (offset >= lost_at) return fail(why);
            n = std::min(n, lost_at - offset);
            if (!sink(data.data() + offset, (size_t)n)) return fail("stopped");
            offset += n;
            length -= n;
        }
        return {};
    }
};

// The supplies given one after the other, and what was said of those left.
struct Line
{
    std::vector<std::pair<std::string, std::unique_ptr<Shelf>>> left;
    std::vector<RelaySource::Failure>                            failures;
    size_t                                                       at = 0;
    std::string                                                  apart;   // the supply whose bytes go with nobody else's

    Shelf& add(const std::string& id)
    {
        left.emplace_back(id, std::make_unique<Shelf>());
        return *left.back().second;
    }
    RelaySource source()
    {
        return RelaySource(SIZE, [this](const RelaySource::Failure* failed) -> std::expected<Supply, std::string> {
            if (failed) failures.push_back(*failed);
            if (at == left.size()) return std::unexpected(failed ? failed->why : "nobody has it");
            auto& next = left[at++];
            return Supply{ next.first, std::move(next.second), next.first != apart };
        });
    }
};

struct Got
{
    Bytes bytes;
    Done  done;
};

Got stream(Source& s, uint64_t offset, uint64_t length)
{
    Got g;
    g.done = s.stream(offset, length, [&](const uint8_t* d, size_t n) {
        g.bytes.insert(g.bytes.end(), d, d + n);
        return true;
    });
    return g;
}

Bytes part(uint64_t offset, uint64_t length)
{
    const Bytes b = body();
    return Bytes(b.begin() + (long)offset, b.begin() + (long)(offset + length));
}

void test_goes_on_at_any_byte()
{
    for (uint64_t cut = 100; cut <= 9'100; cut += 97) {
        Line  line;
        auto& club = line.add("club");
        club.lost_at = cut;
        auto&       home = line.add("home");
        const auto  seen = home.seen;
        RelaySource src = line.source();
        const Got   g = stream(src, 100, 9'000);
        CHECK(g.done);
        CHECK(g.bytes == part(100, 9'000));
        if (cut == 9'100) {
            CHECK(seen->asked.empty());   // it had given everything
            continue;
        }
        CHECK(seen->asked == (std::vector<std::pair<uint64_t, uint64_t>>{ { cut, 9'100 - cut } }));
        CHECK(line.failures.size() == 1 && line.failures[0].id == "club" && !line.failures[0].wrong);
        // What each gave
        const auto& given = src.given();
        if (cut == 100) CHECK(given.size() == 1 && given[0].id == "home" && given[0].bytes == 9'000);
        else CHECK(given.size() == 2 && given[0].bytes == cut - 100 && given[1].bytes == 9'100 - cut);
    }
}

void test_none_left()
{
    Line line;
    line.add("club").lost_at = 500;
    line.add("home").lost_at = 700;
    RelaySource src = line.source();
    const Got   g = stream(src, 0, SIZE);
    CHECK(!g.done && g.done.error().starts_with("transport:"));
    CHECK(g.bytes == part(0, 700));
    CHECK(line.failures.size() == 2);
}

void test_stops_are_not_failures()
{
    Line line;
    line.add("club");
    line.add("home");
    RelaySource src = line.source();
    const Done  stopped = src.stream(0, SIZE, [](const uint8_t*, size_t) { return false; });
    CHECK(!stopped && stopped.error() == "stopped");
    const Got past = stream(src, SIZE - 10, 20);
    CHECK(!past.done && past.bytes.empty());
    CHECK(line.failures.empty());

    Line  gone;
    auto& club = gone.add("club");
    club.lost_at = 50;
    club.why = "cancelled";
    gone.add("home");
    RelaySource other = gone.source();
    const Got   g = stream(other, 0, SIZE);
    CHECK(!g.done && g.done.error() == "cancelled");
    CHECK(gone.failures.empty());
}

// Headers and content metas are not checked by a hash of their own: never made of two supplies' bytes.
void test_read_from_one_alone()
{
    Line  line;
    auto& club = line.add("club");
    club.data.assign(SIZE, 0xEE);
    club.lost_at = 1'500;
    line.add("home");
    RelaySource src = line.source();
    Bytes       out(1'000);
    CHECK(src.read(1'000, out.data(), out.size()));
    CHECK(out == part(1'000, 1'000));
}

void test_mixed_content_read_again_from_one()
{
    Line  line;
    auto& club = line.add("club");
    club.data[1'200] ^= 1;
    club.lost_at = 2'000;
    auto&       home = line.add("home");
    const auto  seen = home.seen;
    RelaySource src = line.source();
    CHECK(stream(src, 1'000, 3'000).bytes != part(1'000, 3'000));
    CHECK(src.again(1'000, 3'000));
    CHECK(line.failures.size() == 1);   // nobody is accused: whose bytes were wrong is not known
    CHECK(stream(src, 1'000, 3'000).bytes == part(1'000, 3'000));
    CHECK(seen->asked.back() == std::make_pair(uint64_t(1'000), uint64_t(3'000)));
}

void test_wrong_from_one_alone()
{
    Line  line;
    auto& club = line.add("club");
    club.data[1'200] ^= 1;
    line.add("home");
    RelaySource src = line.source();
    CHECK(stream(src, 1'000, 3'000).done);
    CHECK(src.again(1'000, 3'000));
    CHECK(line.failures.size() == 1 && line.failures[0].wrong && line.failures[0].id == "club");
    CHECK(src.given()[0].wrong);
    CHECK(stream(src, 1'000, 3'000).bytes == part(1'000, 3'000));
    // The next content, not read alone any more
    CHECK(stream(src, 5'000, 100).bytes == part(5'000, 100));
}

void test_wrong_and_nobody_else()
{
    Line line;
    line.add("club").data[1'200] ^= 1;
    RelaySource src = line.source();
    CHECK(stream(src, 1'000, 3'000).done);
    CHECK(!src.again(1'000, 3'000));
}

// Not accused when what differs is a name: the caller says so.
void test_doubt_without_blame()
{
    Line line;
    line.add("club");
    line.add("home");
    RelaySource src = line.source();
    CHECK(stream(src, 1'000, 300).done);
    CHECK(src.again(1'000, 300, false));
    CHECK(line.failures.size() == 1 && line.failures[0].doubt && !line.failures[0].wrong && !src.given()[0].wrong);
    // The other one gives the same: the first goes on, nothing asked of who comes next
    CHECK(stream(src, 1'000, 300).bytes == part(1'000, 300));
    src.compared(true);
    CHECK(stream(src, 2'000, 300).bytes == part(2'000, 300));
    CHECK(line.failures.size() == 1 && src.given()[0].id == "club" && src.given()[0].bytes == 600 && !src.given()[0].wrong);
}

// It gives something else, and right: the first was wrong.
void test_doubt_was_right()
{
    Line line;
    line.add("club").data[1'200] ^= 1;
    line.add("home");
    line.add("den");
    RelaySource src = line.source();
    CHECK(stream(src, 1'000, 300).done);
    CHECK(src.again(1'000, 300, false));
    CHECK(stream(src, 1'000, 300).bytes == part(1'000, 300));
    src.compared(false);
    CHECK(line.failures.size() == 2 && line.failures[1].wrong && line.failures[1].id == "club" && src.given()[0].wrong);
    CHECK(stream(src, 2'000, 300).bytes == part(2'000, 300));
}

// Nobody else to ask: the one that has it goes on.
void test_doubt_and_nobody_else()
{
    Line line;
    line.add("club");
    RelaySource src = line.source();
    CHECK(stream(src, 1'000, 300).done);
    CHECK(!src.again(1'000, 300, false));
    CHECK(stream(src, 2'000, 300).bytes == part(2'000, 300));
    CHECK(line.at == 1);
}

// What an earlier run read came from whoever: taken as mixed.
void test_partly_read_before()
{
    Line line;
    line.add("club");
    RelaySource src = line.source();
    CHECK(stream(src, 2'000, 2'000).done);
    CHECK(src.again(1'000, 3'000));
    CHECK(line.failures.empty());
    CHECK(stream(src, 1'000, 3'000).bytes == part(1'000, 3'000));
}

// Read alone and lost on the way: from its start again, from the next one.
void test_lost_while_alone()
{
    Line line;
    line.add("club").lost_at = 2'000;
    line.add("home").lost_at = 3'000;
    auto&       den = line.add("den");
    const auto  seen = den.seen;
    RelaySource src = line.source();
    CHECK(!stream(src, 1'000, 1'500).bytes.empty());   // club, then home
    CHECK(src.again(1'000, 3'000));
    const Got cut = stream(src, 1'000, 3'000);
    CHECK(!cut.done && cut.done.error() == RelaySource::FROM_ITS_START);
    CHECK(seen->asked.empty());
    CHECK(src.again(1'000, 3'000));
    CHECK(stream(src, 1'000, 3'000).bytes == part(1'000, 3'000));
}

// A part that does not match what the server listed, none of which was given: that server is left, and the next one
// goes on at that byte.
void test_wrong_part()
{
    for (const bool small : { false, true }) {
        Line  line;
        auto& club = line.add("club");
        club.lost_at = 2'000;
        club.why = Source::WRONG_BYTES;
        auto&       home = line.add("home");
        const auto  seen = home.seen;
        RelaySource src = line.source();
        if (small) {
            Bytes out(300);
            CHECK(src.read(1'900, out.data(), out.size()) && out == part(1'900, 300));
        }
        else {
            CHECK(stream(src, 1'000, 3'000).bytes == part(1'000, 3'000));
            CHECK(seen->asked == (std::vector<std::pair<uint64_t, uint64_t>>{ { 2'000, 2'000 } }));
        }
        CHECK(line.failures.size() == 1 && line.failures[0].wrong);
        const auto wrong = std::ranges::find(src.given(), "club", &RelaySource::Given::id);
        CHECK(wrong != src.given().end() && wrong->wrong);
    }
}

// The same server again after that, by other means: it is not said to be wrong.
void test_wrong_part_then_the_same()
{
    Line  line;
    auto& club = line.add("club");
    club.lost_at = 2'000;
    club.why = Source::WRONG_BYTES;
    line.add("club");
    RelaySource src = line.source();
    CHECK(stream(src, 1'000, 3'000).bytes == part(1'000, 3'000));
    CHECK(src.given().size() == 1 && !src.given()[0].wrong);
}

// One whose bytes do not go with another's: a content begun is taken from its start, one not begun just goes on.
void test_not_mixed()
{
    for (const uint64_t cut : { 1'000, 2'000 }) {
        Line line;
        line.add("club").lost_at = cut;
        auto& home = line.add("home");
        line.apart = "home";
        const auto  seen = home.seen;
        RelaySource src = line.source();
        const Got   g = stream(src, 1'000, 3'000);
        if (cut == 1'000) {
            CHECK(g.done && g.bytes == part(1'000, 3'000));
            continue;
        }
        CHECK(!g.done && g.done.error() == Source::FROM_ITS_START && seen->asked.empty());
        CHECK(src.again(1'000, 3'000) && line.failures.size() == 1 && !src.given()[0].wrong);
        CHECK(stream(src, 1'000, 3'000).bytes == part(1'000, 3'000));
        CHECK(stream(src, 5'000, 100).done);
    }
}

void test_again_ends()
{
    Line line;
    line.add("club");
    RelaySource src = line.source();
    int         times = 0;
    while (times < 100 && src.again(1'000, 3'000)) times++;   // never all from one: nothing read
    CHECK(times < 20);
}

// A supply that reads from two: each one's bytes are its own, and a content that does not match is read again without them.
void test_two_in_one()
{
    struct Both : Shelf
    {
        std::string giving = "club";
        bool        by_one = false;
        void        alone(bool on) override { by_one = on; }
        Done        stream(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink) override
        {
            return Shelf::stream(offset, length, [&](const uint8_t* d, size_t n) {
                giving = !by_one && offset < 5'000 ? "home" : "club";
                offset += n;
                return sink(d, n);
            });
        }
    };
    Both*       both = nullptr;
    RelaySource src(SIZE, [&](const RelaySource::Failure*) -> std::expected<Supply, std::string> {
        auto made = std::make_unique<Both>();
        both = made.get();
        return Supply{ "club", std::move(made), true, [both]() -> const std::string& { return both->giving; } };
    });
    CHECK(src.stream(0, SIZE, [](const uint8_t*, size_t) { return true; }));
    const auto bytes_of = [&](const std::string& id) {
        const auto it = std::ranges::find(src.given(), id, &RelaySource::Given::id);
        return it == src.given().end() ? 0 : it->bytes;
    };
    CHECK(bytes_of("home") >= 5'000 && bytes_of("home") < 5'400 && bytes_of("home") + bytes_of("club") == SIZE);
    CHECK(src.again(0, SIZE));   // from several: nobody is blamed
    CHECK(src.stream(0, SIZE, [](const uint8_t*, size_t) { return true; }) && both->by_one);
    CHECK(std::ranges::none_of(src.given(), &RelaySource::Given::wrong));
}
}   // namespace

int main()
{
    test_goes_on_at_any_byte();
    test_wrong_part();
    test_wrong_part_then_the_same();
    test_not_mixed();
    test_none_left();
    test_stops_are_not_failures();
    test_read_from_one_alone();
    test_mixed_content_read_again_from_one();
    test_wrong_from_one_alone();
    test_wrong_and_nobody_else();
    test_doubt_without_blame();
    test_doubt_was_right();
    test_doubt_and_nobody_else();
    test_partly_read_before();
    test_lost_while_alone();
    test_again_ends();
    test_two_in_one();
    return CHECK_DONE("relay source: on from the byte reached, from one alone when it is not right, the wrong one left");
}
