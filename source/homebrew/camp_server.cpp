// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "homebrew/camp_server.hpp"

#ifndef __EMSCRIPTEN__   // a page has no sockets: source/sim/web_camp.cpp

#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <utility>

#include "util/klog.hpp"

using Clock = std::chrono::steady_clock;
using std::chrono::milliseconds;

struct CampServer::Client
{
    int               fd = -1;
    Clock::time_point until;
    std::string       request;
};

namespace
{
constexpr int          TURN_MS = 50;   // how soon stop() is seen
constexpr milliseconds ANSWER{ 2000 }, LEAVING{ 400 };

bool ready(int fd, short what, Clock::time_point until)
{
    const auto left = std::chrono::duration_cast<milliseconds>(until - Clock::now()).count();
    pollfd     one{ fd, what, 0 };
    return left > 0 && ::poll(&one, 1, (int)left) > 0 && (one.revents & what);
}

void send_whole(int fd, const std::string& text)
{
    const auto until = Clock::now() + ANSWER;
    size_t     sent = 0;
    while (sent < text.size() && ready(fd, POLLOUT, until)) {
        const ssize_t n = ::send(fd, text.data() + sent, text.size() - sent, MSG_NOSIGNAL);
        if (n > 0) sent += (size_t)n;
        else if (n == 0 || (errno != EINTR && errno != EAGAIN)) break;
    }
    if (sent < text.size()) klog::debug("camp", "an answer was cut: {} of {} bytes", sent, text.size());
}

// The answer is read before the connection goes: closed with bytes unread, it would be dropped.
void leave(int fd)
{
    ::shutdown(fd, SHUT_WR);
    const auto until = Clock::now() + LEAVING;
    char       rest[512];
    while (ready(fd, POLLIN, until) && ::recv(fd, rest, sizeof rest, 0) > 0) {}
}

// Of the local network, or this very machine (the desktop build's tests).
bool from_here(const sockaddr_in& from)
{
    char text[INET_ADDRSTRLEN] = {};
    if (!::inet_ntop(AF_INET, &from.sin_addr, text, sizeof text)) return false;
    return camp::private_address(text) || (ntohl(from.sin_addr.s_addr) >> 24) == 127;
}
}   // namespace

bool CampServer::start(Plan what, Done over_with, std::string* why)
{
    this->stop();
    this->plan = std::move(what);
    this->done = std::move(over_with);
    this->got.reset();
    const auto fail = [&](const char* step) {
        klog::error("camp", "cannot listen: {} (errno {})", step, errno);
        *why = step;
        if (this->listener >= 0) ::close(this->listener);
        this->listener = -1;
        return false;
    };
    this->listener = ::socket(AF_INET, SOCK_STREAM, 0);
    if (this->listener < 0) return fail("no socket");
    sockaddr_in here{};
    here.sin_family = AF_INET;
    here.sin_addr.s_addr = htonl(INADDR_ANY);
    here.sin_port = htons(this->plan.port);
    socklen_t size = sizeof here;
    if (::bind(this->listener, (sockaddr*)&here, sizeof here) != 0) return fail("no port");
    if (::listen(this->listener, (int)CLIENTS) != 0) return fail("the port does not listen");
    if (::fcntl(this->listener, F_SETFL, O_NONBLOCK) != 0) return fail("the port would block");
    if (::getsockname(this->listener, (sockaddr*)&here, &size) != 0) return fail("the port is not known");
    this->at = ntohs(here.sin_port);
    this->over = false;
    this->thread = std::thread([this]() { this->run(); });
    klog::info("camp", "waiting for a camp on port {}, {} s at most", this->at, std::chrono::duration_cast<std::chrono::seconds>(this->plan.lasts).count());
    return true;
}

void CampServer::stop()
{
    this->over = true;
    if (this->thread.joinable()) this->thread.join();
}

void CampServer::run()
{
    const auto          until = Clock::now() + this->plan.lasts;
    std::vector<Client> clients;
    while (!this->over && !this->got && Clock::now() < until) {
        std::vector<pollfd> polled;
        for (const Client& c : clients) polled.push_back({ c.fd, POLLIN, 0 });
        if (clients.size() < CLIENTS) polled.push_back({ this->listener, POLLIN, 0 });
        if (::poll(polled.data(), polled.size(), TURN_MS) < 0 && errno != EINTR) {
            klog::error("camp", "the wait failed (errno {})", errno);
            break;
        }
        for (size_t i = clients.size(); i-- > 0 && !this->got;) {
            const bool heard = polled[i].revents == 0 || this->hear(clients[i]);
            if (heard && Clock::now() < clients[i].until) continue;
            if (heard) klog::debug("camp", "a connection said too little in its time: {} bytes", clients[i].request.size());
            ::close(clients[i].fd);
            clients.erase(clients.begin() + (long)i);
        }
        if (this->got || polled.back().fd != this->listener || !(polled.back().revents & POLLIN)) continue;
        sockaddr_in from{};
        socklen_t   size = sizeof from;
        const int   fd = ::accept(this->listener, (sockaddr*)&from, &size);
        if (fd < 0) continue;
        if (!from_here(from) || ::fcntl(fd, F_SETFL, O_NONBLOCK) != 0) {
            klog::warn("camp", "a connection from outside the local network, closed");
            ::close(fd);
            continue;
        }
        klog::verbose("camp", "a connection, {} open", clients.size() + 1);
        clients.push_back({ fd, Clock::now() + this->plan.patience, "" });
    }
    for (const Client& c : clients) ::close(c.fd);
    ::close(this->listener);
    this->listener = -1;
    klog::info("camp", "no longer listening: {}", this->got ? "a camp came" : this->over ? "left" : "nobody came in time");
    if (!this->over) this->done(this->got);
}

bool CampServer::hear(Client& client)
{
    char          buffer[2048];
    const ssize_t n = ::recv(client.fd, buffer, sizeof buffer, 0);
    if (n < 0 && (errno == EAGAIN || errno == EINTR)) return true;
    if (n <= 0) {
        klog::verbose("camp", "a connection left after {} bytes", client.request.size());
        return false;
    }
    client.request.append(buffer, (size_t)n);
    if (!camp::may_become(client.request)) {
        // A browser tries TLS first when it is set to: closed at once, it goes on without
        klog::debug("camp", "not a request to answer, closed after {} bytes", client.request.size());
        return false;
    }
    if (client.request.find("\r\n\r\n") == std::string::npos) return true;
    const auto asked = camp::read(client.request, this->plan.code, this->plan.console);
    if (!asked) {
        klog::warn("camp", "a request without the code, refused");
        send_whole(client.fd, camp::nothing());
    } else {
        klog::debug("camp", "a camp: {} homebrew for this console, {} name(s) refused", asked->ids.size(), asked->refused);
        send_whole(client.fd, camp::page(this->plan.language, this->plan.title, asked->ids.empty() ? this->plan.none : this->plan.text, asked->ids));
        this->got = asked;
    }
    leave(client.fd);
    return false;
}

#endif
