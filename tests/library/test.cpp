// source/library/catalog: address resolution, title id kinds, and the text a
// screen shows of a server's.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <string>

#include "check.h"
#include "library/catalog.hpp"

using namespace library;

namespace
{
void test_resolve()
{
    const std::string base = "https://h.example:8443/a/b/index.json?k=v";
    CHECK(resolve(base, "c.nsp") == "https://h.example:8443/a/b/c.nsp");
    CHECK(resolve(base, "./c.nsp") == "https://h.example:8443/a/b/c.nsp");
    CHECK(resolve(base, "../c.nsp") == "https://h.example:8443/a/c.nsp");
    CHECK(resolve(base, "../../../../c.nsp") == "https://h.example:8443/c.nsp");
    CHECK(resolve(base, "/x/y?z=1") == "https://h.example:8443/x/y?z=1");
    CHECK(resolve(base, "//cdn.example/f") == "https://cdn.example/f");
    CHECK(resolve(base, "HTTPS://Other/f") == "https://Other/f");
    CHECK(resolve(base, "http://other/f") == "");
    CHECK(resolve(base, "ftp://other/f") == "");
    CHECK(resolve(base, "javascript:alert(1)") == "");
    CHECK(resolve("https://h.example", "c") == "https://h.example/c");
    CHECK(resolve("http://h.example/", "c") == "");
    CHECK(resolve("https://", "c") == "");
    CHECK(resolve(base, "") == "");
}

void test_titles()
{
    CHECK(kind_of(0x0100AAAA00010000ull) == Kind::Base);
    CHECK(kind_of(0x0100AAAA00010800ull) == Kind::Update);
    CHECK(kind_of(0x0100AAAA00011001ull) == Kind::Dlc);
    CHECK(kind_of(0x0100AAAA00010123ull) == Kind::Unknown);
    CHECK(kind_of(0) == Kind::Unknown);
    CHECK(base_of(0x0100AAAA00010800ull) == 0x0100AAAA00010000ull);
    CHECK(base_of(0x0100AAAA00011001ull) == 0x0100AAAA00010000ull);
    CHECK(base_of(0x0100AAAA00011fffull) == 0x0100AAAA00010000ull);
    // Display text: bounded without cutting a character, controls made spaces.
    CHECK(display_text("a\tb\x7f", 10) == "a b ");
    CHECK(display_text("\xc3\xa9t\xc3\xa9", 4) == "\xc3\xa9t");
    CHECK(display_text("ab\xe2\x82", 10) == "ab\xef\xbf\xbd\xef\xbf\xbd");   // an unfinished sequence replaced
    CHECK(display_text("a\xff\xc0\xaf" "b", 20) == "a\xef\xbf\xbd\xef\xbf\xbd\xef\xbf\xbd" "b");   // invalid, overlong
    // Several lines: their breaks kept (a web form's too), each line as above, the whole at most `max` bytes.
    CHECK(display_lines("one\r\ntwo\tb\n\nthree", 100) == "one\ntwo b\n\nthree");
    CHECK(display_lines("one\ntwo", 5) == "one\nt" && display_lines("one\ntwo", 3) == "one" && display_lines("", 9).empty());
    CHECK(display_text("\xed\xa0\x80", 20) == "\xef\xbf\xbd\xef\xbf\xbd\xef\xbf\xbd");   // a surrogate
}
}   // namespace

int main()
{
    test_resolve();
    test_titles();
    CHECK_DONE("library: addresses, title ids and shown text passed");
}
