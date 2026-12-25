// download/sent_games.cpp: the answers kept in their order and said once, a
// final one having the last word; the file written and read back with the keys
// another version put there, a newer one left alone; what became of a game,
// from the downloads and the console, and why it failed in a server's words.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "temp_dir.hpp"
#include "download/recovery.hpp"
#include "download/sent_games.hpp"

#include <string>

#include "util/paths.hpp"

using namespace sent_games;
using download::Job;
using download::State;

namespace
{
constexpr uint64_t GAME = 0x0100ABCD00010000, OTHER = 0x0100ABCD00020000;

void test_words()
{
    Of of;
    CHECK(of.accept == "ask" && of.told.empty());
    of.say("pk_1", "seen");
    of.say("pk_1", "seen");
    CHECK(of.words.size() == 1 && !of.decided("pk_1"));
    of.follows.push_back({ "pk_1", GAME });
    of.say("pk_1", "queued");
    CHECK(of.words.size() == 2 && of.decided("pk_1") && of.follows_it("pk_1"));
    of.say("pk_1", "failed", "space");
    CHECK(of.words.size() == 3 && !of.follows_it("pk_1") && of.decided("pk_1"));
    of.say("pk_1", "installed");   // over: the server takes no other
    of.say("", "declined");
    CHECK(of.words.size() == 3 && of.words.back() == (Word{ "pk_1", "failed", "space" }));
    of.said({ "pk_1", "seen", "" });
    of.said({ "pk_9", "seen", "" });
    CHECK(of.words.size() == 2 && of.words.front().state == "queued");
    for (size_t i = 0; i < Book::MAX_WORDS + 5; i++) of.say("x" + std::to_string(i), "declined");
    CHECK(of.words.size() == Book::MAX_WORDS);
}

void test_file()
{
    Book book;
    Of&  of = book.of("u-1");
    of.accept = "auto", of.told = "ask", of.console = "d_1";
    of.say("pk_1", "failed", "space");
    of.follows.push_back({ "pk_2", GAME });
    const std::string text = book.to_json(R"({"schema":1,"later":{"a":1},"servers":{"gone":{}}})");
    CHECK(text.find("\"later\"") != std::string::npos && text.find("gone") == std::string::npos && text.find("\"schema\": 1") != std::string::npos);

    Book again;
    CHECK(again.from_json(text) && again.find("u-1") && !again.find("u-2"));
    const Of& read = *again.find("u-1");
    CHECK(read.accept == "auto" && read.told == "ask" && read.console == "d_1" && read.words == of.words && read.follows == of.follows);

    // What another version wrote in a server's part stays; what is no answer does not.
    CHECK(again.from_json(R"({"servers":{"u-1":{"accept":"dance","shape":[1],"words":[{"id":"a"},7,{"id":"b","state":"seen"}],"follows":[{"id":"c","title_id":"zz"}]},"u-2":3}})"));
    CHECK(again.find("u-1")->accept == "ask" && again.find("u-1")->words.size() == 1 && again.find("u-1")->follows.empty() && !again.find("u-2"));
    CHECK(again.to_json().find("\"shape\"") != std::string::npos);

    CHECK(!again.from_json("not json") && !again.find("u-1"));
    CHECK(!again.from_json(R"({"schema":2,"servers":{"u-1":{}}})") && !again.find("u-1"));
    CHECK(Book::newer(R"({"schema":2})") && !Book::newer(R"({"schema":1})") && !Book::newer("") && !Book::newer("{}"));
}

void test_card()
{
    TempDir tmp("sent_games", TempDir::Enter);   // paths::data_dir() is ./pulka_data on the host
    CHECK(!load().find("u-1"));
    Book book;
    book.of("u-1").say("pk_1", "declined");
    std::string why;
    CHECK(save(book, &why) && why.empty());
    CHECK(load().find("u-1") && load().find("u-1")->words.size() == 1);
    book.forget("u-1");
    CHECK(save(book, &why) && !load().find("u-1"));
    // A newer version's file is not written over.
    CHECK(paths::atomic_write(file(), R"({"schema":9,"servers":{"u-1":{}}})", &why));
    CHECK(!save(book, &why) && !why.empty());
    std::string text;
    CHECK(paths::read_file(file(), text) && text.find("\"schema\":9") != std::string::npos);
}

Job job(State state, const std::string& error = "", double retry_at = 0, uint64_t game = GAME)
{
    Job j;
    j.game_id = j.title_id = game;
    j.state = state, j.error = error, j.retry_at = retry_at;
    return j;
}

void test_outcomes()
{
    for (const State s : { State::Waiting, State::Running, State::Paused })
        CHECK(outcome(GAME, { job(State::Done), job(s) }, true).end == End::Pending);
    CHECK(outcome(GAME, { job(State::Failed, "HTTP 503", 12) }, false).end == End::Pending);
    CHECK(outcome(GAME, { job(State::Done) }, true).end == End::Installed);
    CHECK(outcome(GAME, { job(State::Done) }, false).end == End::Pending);   // the console's list is a moment late
    CHECK(outcome(GAME, {}, true).end == End::Installed);                    // cleared from the downloads
    CHECK(outcome(GAME, {}, false).end == End::Removed);
    CHECK(outcome(GAME, { job(State::Waiting, "", 0, OTHER) }, false).end == End::Removed);
    const Outcome cut = outcome(GAME, { job(State::Done), job(State::Failed, "HTTP 404") }, true);
    CHECK(cut.end == End::Failed && cut.reason == "gone");

    CHECK(reason_of(job(State::Failed, "HTTP 503")) == "download" && reason_of(job(State::Failed, "HTTP 401")) == "download");
    CHECK(reason_of(job(State::Failed, download::SERVER_GONE)) == "gone");
    CHECK(reason_of(job(State::Failed, "a thing never seen")) == "other" && reason_of(job(State::Failed, download::NEWER_JOURNAL)) == "other");
    Job unsigned_one = job(State::Failed, "a content");
    unsigned_one.unsigned_content = true;
    CHECK(reason_of(unsigned_one) == "install");
}
}   // namespace

int main()
{
    test_words();
    test_file();
    test_card();
    test_outcomes();
    return CHECK_DONE("sent games: answers in order, the file, a newer one left alone, what became of a game passed");
}
