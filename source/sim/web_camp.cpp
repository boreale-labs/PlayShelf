// The web simulator's camp_server: a page cannot listen, so the demo's phone
// sends its camp by itself a few seconds later, as a real one would: some of
// the demo source's homebrew, and a name it does not have.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "homebrew/camp_server.hpp"

namespace
{
constexpr auto DEMO_PHONE = std::chrono::seconds(6), TURN = std::chrono::milliseconds(50);
}

struct CampServer::Client
{
};

bool CampServer::start(Plan what, Done over_with, std::string*)
{
    this->stop();
    this->plan = std::move(what);
    this->done = std::move(over_with);
    this->at = 49300;
    this->over = false;
    this->thread = std::thread([this]() { this->run(); });
    return true;
}

void CampServer::stop()
{
    this->over = true;
    if (this->thread.joinable()) this->thread.join();
}

void CampServer::run()
{
    for (auto waited = TURN; waited < DEMO_PHONE && !this->over; waited += TURN) std::this_thread::sleep_for(TURN);
    if (this->over) return;
    const std::string request = "GET /" + this->plan.code + "?" + this->plan.console + "=tide-clock,night-shift,open-quay,card-keeper,left-behind HTTP/1.1\r\n\r\n";
    this->done(camp::read(request, this->plan.code, this->plan.console));
}
