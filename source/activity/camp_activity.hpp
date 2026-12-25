// CampActivity — the homebrew a visitor of Bivouac keeps in "My camp", passed
// between a phone and this console (homebrew/camp).
//
// To the phone: a QR code of what is installed here and that Bivouac lists.
// From the phone: a QR code that says where this console waits, for a few
// minutes and one camp (homebrew/camp_server, stopped with this screen); then
// what came, each with its risks as its sheet has them. That list is only a
// list: nothing is ticked, and what is ticked here goes through the same
// questions as an install from its page (action/source_install).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <aurore.hpp>
#include <aurore/cadran/ui/guarded.hpp>

#include "action/source_flow.hpp"
#include "homebrew/camp_server.hpp"
#include "ui/ui.hpp"
#include "util/keep_awake.hpp"

class CampActivity : public aurore::Activity
{
  public:
    enum class Way { ToPhone, FromPhone };

    CONTENT_FROM_XML_RES("activity/camp.xml");

    explicit CampActivity(Way asked) : way(asked) {}
    ~CampActivity() override;
    void onContentAvailable() override;
    void onResume() override;

    // The line of the homebrew's menu that asks which way; nullopt when Bivouac is turned off.
    static std::optional<ui::Choice> choice();

  private:
    // What a homebrew's card says that comes or changes after it is made.
    struct Card
    {
        aurore::View* off = nullptr;
        aurore::View* on = nullptr;
        aurore::Box*  risks = nullptr;
    };

    static void open(Way way);

    void show_link();
    void wait();
    void tick();
    void came(const std::optional<camp::Asked>& asked);
    void stopped(const char* icon, const std::string& title, const std::string& text, const std::string& detail, const std::string& again);
    void show_list();
    void add_group(const std::string& title, const std::string& note, const std::vector<const open_source::Row*>& rows, bool to_choose);
    aurore::Box* card(const open_source::Row& row, bool to_choose);
    void         fill_risks(const open_source::Row& row);
    void         read_next();
    void         choose(const std::string& id);
    void         choose_all();
    void         install();
    void         say_count();
    aurore::Box* fresh();                          // an empty box in place of what was shown
    void         put(aurore::Box* box, aurore::View* focus);
    const open_source::Row* row_of(const std::string& id) const;
    // Its two sides: the QR code, and a column for the words.
    aurore::Box* beside_code(aurore::Box* box, const std::string& url, float side);

    Way                                                 way;
    CampServer                                          server;
    std::optional<keep_awake::Guard>                    awake;
    std::chrono::steady_clock::time_point               until;
    aurore::Label*                                      left = nullptr;       // how long it still waits
    aurore::Box*                                        content = nullptr;
    aurore::Box*                                        next = nullptr;       // being made
    std::vector<std::string>                            ids;                  // what came that Bivouac has, by name
    size_t                                              unknown = 0;
    std::set<std::string>                               chosen;
    std::map<std::string, std::optional<open_source::Sheet>> sheets;          // nullopt: not read, tried once
    std::vector<std::string>                            to_read;
    bool                                                reading = false;
    std::map<std::string, Card>                         cards;
    aurore::Box*                                        go = nullptr;
    int                                                 listener = 0;
    ui::Alive                                           alive = ui::make_alive();

    AURORE_BIND(aurore::Box, root, "camp_root");
};
