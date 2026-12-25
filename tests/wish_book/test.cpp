// library/wish_book.cpp: two lists made one, a game changed here since never
// undone by what the server says, one missing there taken off only when it was
// there; the file written and read back with the keys another version put
// there, a newer one left alone.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "library/wish_book.hpp"

#include <string>

using namespace wish_book;
using Ids = std::vector<uint64_t>;

namespace
{
constexpr uint64_t A = 0x0100ABCD00010000, B = 0x0100ABCD00020000, C = 0x0100ABCD00030000, D = 0x0100ABCD00040000;
constexpr size_t   MOST = 500;

void test_first_agreement()
{
    Of of;
    CHECK(of.choice == Choice::Unanswered);
    of.agree({ B, A }, 1000);   // B is the latest
    CHECK(of.choice == Choice::On && of.changes.size() == 2);
    CHECK(of.changes[0] == (Change{ A, true, 999 }) && of.changes[1] == (Change{ B, true, 1000 }));
    Ids games = { B, A };
    // The server has A already, and C, D that this console did not know
    CHECK(of.take(true, { { C, false, "Starhop Voyage", 50 }, { A, false, "Frostline Tales", 10 }, { D, false, "", 40 } }, &games, MOST) == 0);
    CHECK((games == Ids{ C, D, B, A }));
    CHECK(of.to_tell() == std::vector<Change>({ { B, true, 1000 } }));
    of.told(std::vector<Change>(of.changes));
    of.take(false, { { B, false, "", 1000 } }, &games, MOST);
    CHECK(of.changes.empty() && of.there.size() == 4 && games.size() == 4);
}

void test_changes()
{
    Of of;
    of.agree({}, 1);
    Ids games;
    of.take(true, { { A, false, "", 1 }, { B, false, "", 2 } }, &games, MOST);
    CHECK((games == Ids{ B, A }));
    // Taken off there: gone here; one of another list than the server's stays
    games.push_back(C);
    of.take(false, { { A, true, "", 3 } }, &games, MOST);
    CHECK((games == Ids{ B, C }) && !of.there.contains(A));
    of.take(true, {}, &games, MOST);
    CHECK((games == Ids{ C }) && of.there.empty());

    // Taken off here while the server still has it: not put back
    of.take(true, { { A, false, "", 1 }, { B, false, "", 2 } }, &games, MOST);
    of.compare(games, { A, C }, 90);
    games = { A, C };
    CHECK(of.to_tell() == std::vector<Change>({ { B, false, 90 } }));
    of.take(true, { { A, false, "", 1 }, { B, false, "", 2 } }, &games, MOST);
    CHECK((games == Ids{ A, C }));
    // Wished for again before it was told: nothing is left to tell, the last word counts
    const auto on_its_way = of.changes;
    of.compare({ A, C }, { B, A, C }, 95);
    CHECK(of.to_tell().empty() && of.changes.size() == 1);
    of.told(on_its_way);
    CHECK(of.changes.size() == 1 && of.changes[0].at == 95);
    of.compare({}, { 0 }, 1);
    CHECK(of.changes.size() == 1);
}

void test_no_room()
{
    Of of;
    of.agree({ A }, 1);
    Ids games = { A };
    CHECK(of.take(true, { { B, false, "", 1 }, { C, false, "", 2 } }, &games, 2) == 1);
    CHECK((games == Ids{ B, A }) && of.there.size() == 2);
    // The one left out is not taken for one taken off here
    of.told(std::vector<Change>(of.changes));
    CHECK(of.to_tell().empty());
    for (uint64_t i = 1; i <= Book::MAX_CHANGES + 5; i++) of.change(i << 16, true, 1);
    CHECK(of.changes.size() == Book::MAX_CHANGES);
}

void test_off()
{
    Of of;
    of.agree({ A }, 1);
    of.generation = "g_1";
    of.rev        = 4;
    Of again = of;
    of.refuse(false);
    CHECK(of.choice == Choice::Off && !of.erase && of.changes.empty() && of.generation.empty() && !of.rev);
    again.refuse(true);
    CHECK(again.choice == Choice::Off && again.erase && again.generation == "g_1");
    again.was_erased();
    CHECK(again.choice == Choice::Unanswered && again.erased && !again.erase && again.generation.empty());
    again.agree({}, 1);
    CHECK(!again.erased);
}

void test_file()
{
    Book book;
    Of&  of = book.of("u-1");
    of.agree({ B, A }, 1'766'000'000'123);
    of.generation = "g_1";
    of.rev        = 42;
    Ids games;
    of.take(false, { { C, false, "Starhop Voyage", 5 } }, &games, MOST);
    book.of("u-2").refuse(true);
    book.of("u-3");
    const std::string text = book.to_json(R"({"schema":1,"later":true})");
    CHECK(text.find("\"schema\": 1") != std::string::npos && text.find("\"later\": true") != std::string::npos && text.find("u-3") == std::string::npos);
    Book back;
    CHECK(back.from_json(text) && back.find("u-1") && back.find("u-2") && !back.find("u-3"));
    const Of* one = back.find("u-1");
    CHECK(one->choice == Choice::On && one->rev == 42u && one->generation == "g_1" && one->changes == of.changes && one->there == of.there);
    CHECK(back.find("u-2")->choice == Choice::Off && back.find("u-2")->erase);
    CHECK(back.name_of(C) == "Starhop Voyage" && back.name_of(A).empty());
    CHECK(back.to_json(text) == text);
    back.forget("u-1");
    CHECK(!back.find("u-1"));

    // A field of a later version is kept; a newer schema is read as empty
    CHECK(back.from_json(R"({"schema":1,"servers":{"u-1":{"choice":"on","installed":{"on":true},"rev":-3,"changes":[{"title_id":"zz","at":1},7],"there":{"x":"y"}}}})"));
    one = back.find("u-1");
    CHECK(one && one->choice == Choice::On && !one->rev && one->changes.empty() && one->there.empty());
    CHECK(back.to_json().find("\"installed\"") != std::string::npos);
    const std::string newer = R"({"schema":2,"servers":{"u-1":{"choice":"on"}}})";
    CHECK(Book::newer(newer) && !back.from_json(newer) && !back.find("u-1"));
    CHECK(!Book::newer("") && !back.from_json("") && !back.from_json("[]"));
}
}   // namespace

int main()
{
    test_first_agreement();
    test_changes();
    test_no_room();
    test_off();
    test_file();
    return CHECK_DONE("wish book: two lists made one, changes kept, no room, turned off, file and schema passed");
}
