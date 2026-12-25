// ShoreCatalogue — the Catalogue in the "horizon" look: the games of the
// library servers, every one's together, each game once with the packages of
// all of them, or one server's. Pills:
// the servers (tab/server_menu), every game, those the console has not, the
// homebrew, and "…" for the sections, the charts and to read again. What is
// searched (Ⓨ), the section and the filter chosen are pills too, while they are
// set. − sorts and filters. As the Catalogue tab (tab/catalogue_tab), whose
// choices it shares (tab/shelf_choice). Without a server, the way to a first one.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "activity/shore_shelf.hpp"

class ShoreCatalogue : public ShoreShelf
{
  public:
    ShoreCatalogue(shore_parts::Home home, horizon_scene::Canvas& canvas, horizon_scene::Scene& scene);
    ~ShoreCatalogue() override;

    void refresh() override;

  protected:
    void        make_chips() override;
    std::string line_of(const Entry& e, const char** ink) const override;
    void        open_page(const Entry& e) override;
    void        search() override;
    void        sort_and_filter() override;
    void        reload() override;
    void        built(const std::vector<uint64_t>& ids) override;

  private:
    using Loaded = std::shared_ptr<const library_flow::Loaded>;

    // The one shown alone: the one chosen, or the only one; nullptr, every one.
    const lantern_kit::Server* alone() const;
    std::vector<lantern_kit::Server> closed_ones() const;   // of those shown, in maintenance
    void                       read_servers();       // those not read yet, one after the other
    std::string                state_key() const;    // what is shown depends on
    void                       read();
    void                       present();
    void                       again();
    std::vector<size_t>        select() const;
    void                       show_shelves(const std::vector<size_t>& games);
    bool                       sections() const;
    void                       facts_came();
    void                       server_menu();
    void                       open_menu();
    void                       pick_section();
    void                       server_saved(const std::string& id);

    std::vector<lantern_kit::Server>   servers;
    std::vector<Loaded>                read_ones;   // the catalogues shown
    Loaded                             source;      // these as one (library_flow::together)
    std::vector<library::Title>        titles;      // of `all`, in the same order
    // Why a server's could not be read, in words
    struct Unread
    {
        std::string text;
        bool        silent = false;   // it did not answer: something the player can look at
        bool        maintenance = false;   // nor failed: it comes back by itself
    };
    std::map<std::string, Unread> why;              // by its id
    bool                               asked = false;   // a catalogue, its answer not come yet
    std::string                        key;
    int                                nlib_listener = 0, maintenance_listener = 0;
};
