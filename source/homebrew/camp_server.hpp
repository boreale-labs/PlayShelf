// camp_server — the few minutes this console listens for a phone's camp
// (homebrew/camp): a port of its own drawn by the system, a random code, one
// request. It serves a page and nothing of the SD card, keeps no more than
// CLIENTS connections of a few seconds each, answers the local network only,
// and closes as soon as a camp came, its time is up or stop() is called.
//
// The connection is plain HTTP, as a browser opens it on a local network
// without a certificate: what passes is a list of names, and it is nothing
// more than a list to choose from here. Host-tested over loopback
// (tests/camp_server); in the browser build, source/sim/web_camp.cpp answers
// instead.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#include "homebrew/camp.hpp"

class CampServer
{
  public:
    static constexpr size_t CLIENTS = 4;

    struct Plan
    {
        std::string               code, console;   // "switch": whose list is taken
        std::string               language;        // of the page that answers
        std::string               title, text;     // what it says once a camp came
        std::string               none;            // the same, with nothing for this console
        std::chrono::milliseconds lasts = std::chrono::minutes(5);
        std::chrono::milliseconds patience = std::chrono::seconds(5);   // with one connection
        uint16_t                  port = 0;        // 0: the system's choice
    };
    // From the listening thread, once, when it no longer listens: the camp, or nullopt when nobody
    // came in time. Not called after stop().
    using Done = std::function<void(std::optional<camp::Asked>)>;

    ~CampServer() { this->stop(); }
    // False, and why, when it cannot listen.
    bool     start(Plan what, Done over, std::string* why);
    void     stop();
    uint16_t port() const { return this->at; }

  private:
    struct Client;
    void run();
    bool hear(Client& client);   // false: over with it

    Plan                       plan;
    Done                       done;
    std::optional<camp::Asked> got;
    int                        listener = -1;
    uint16_t                   at = 0;
    std::atomic<bool>          over{ false };
    std::thread                thread;
};
