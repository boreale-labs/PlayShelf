// library/reads.hpp: the servers read a few at a time, so that one that does not answer keeps no other waiting; each
// one's own answer to who asked for it; one question to the player at a time.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "library/reads.hpp"

using library::Reads;
using Ids = std::vector<std::string>;

namespace
{
void test_a_silent_one_keeps_none_waiting()
{
    Reads<int> r;
    CHECK(!r.any());
    CHECK(r.add("club", 1) && r.add("home", 2) && r.add("den", 3));
    CHECK(r.any() && r.has("club") && r.has("den") && !r.has("attic"));
    CHECK(r.start() == Ids({ "club", "home" }));   // no more at once
    CHECK(r.start().empty());
    // The first of the list still silent: the others come one after the other
    CHECK(r.end("home") == std::vector<int>{ 2 });
    CHECK(r.start() == Ids{ "den" });
    CHECK(r.end("den") == std::vector<int>{ 3 });
    CHECK(r.has("club") && !r.has("den"));
    CHECK(r.end("club") == std::vector<int>{ 1 });
    CHECK(!r.any() && r.end("club").empty());
}

void test_asked_twice()
{
    Reads<int> r;
    CHECK(r.add("club", 1));
    CHECK(!r.add("club", 2));   // read once, both told
    CHECK(r.start() == Ids{ "club" });
    CHECK(!r.add("club", 3));
    CHECK(r.end("club") == std::vector<int>({ 1, 2, 3 }));
    CHECK(r.add("club", 4) && r.start() == Ids{ "club" });   // over: read again
}

void test_questions()
{
    Reads<int> r;
    for (const char* id : { "club", "home", "den" }) (void)r.add(id, 0);
    (void)r.start();
    // The player reads a question for as long as they want: its place goes to the next one
    CHECK(r.ask("club"));
    CHECK(r.start() == Ids{ "den" });
    CHECK(!r.ask("home") && !r.ask("den"));   // one at a time: after that one
    CHECK(r.has("club") && r.has("home"));
    CHECK(r.end("club").size() == 1);
    CHECK(r.next_question() == "home");
    CHECK(r.next_question().empty());   // it is on screen
    // Answered: read again, and it may ask again before those that wait
    r.answered("home");
    CHECK(r.next_question() == "den");
    CHECK(r.end("home").size() == 1 && r.next_question().empty());
    CHECK(r.end("den").size() == 1);
    CHECK(r.next_question().empty() && !r.any());
}
}   // namespace

int main()
{
    test_a_silent_one_keeps_none_waiting();
    test_asked_twice();
    test_questions();
    return CHECK_DONE("library reads: a few at a time, a silent server keeps none waiting, one question at a time passed");
}
