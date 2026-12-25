// HomebrewPanel — the homebrew library servers offer, each once (SPEC.md § 8,
// action/homebrew_flow) as tiles in a box a tab gives it (the Catalogue's
// "Homebrew" view): the catalogues read for the servers shown, their entries as
// tiles like a game's (icon from the server, name, version, or that the
// console has it, in amber with an update), the ones a search keeps, a line
// saying where the reading stands. A on one: its sheet, to install it,
// update it, install it again or remove it (a path that needs consent is
// asked first), and for a port to look for its game data on the SD card.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include <aurore.hpp>
#include <aurore/cadran/ui/guarded.hpp>

#include "action/homebrew_flow.hpp"
#include "lantern_kit/servers.hpp"
#include "view/type_to_find.hpp"

class GameTile;
class ToolChip;

// The "Show" pill both tabs carry: the games, or the homebrew, of a server.
namespace homebrew_kind {
// The pill in step with the choice (`homebrew`: the homebrew is shown).
void show(ToolChip* chip, bool homebrew);
// Asks which of the two to show; `then` gets true for the homebrew.
void pick(bool homebrew, std::function<void(bool)> then);
}

class HomebrewPanel
{
  public:
    // The tiles go in `host`, the reading's state in `status`.
    HomebrewPanel(aurore::Box* tiles_box, aurore::Label* status_label);
    ~HomebrewPanel();

    // Shows the homebrew of `servers`, read first when it was not, one server
    // after the other: the entries whose name holds `query`, only the ones the
    // console has when `installed_only`. Built again only when it changed.
    // `order`: by name, the ones with an update first, or the largest first.
    enum class Order { Name, Updates, Largest };
    void show(const std::vector<lantern_kit::Server>& servers, const std::string& query, bool installed_only, Order order = Order::Name);
    // The sheet of the entry a server lists as `id`, once their homebrew is read.
    void open(const std::string& id);
    // Reads the servers again.
    void reload();
    // How many entries the console has (what the last show() was given).
    size_t count() const { return this->shown_count; }
    // Its tiles, for the letters typed in the tab.
    TypeToFind::Rows find_rows();

    // The tiles' covers from the panel's own left side, not their frames (its look's: pills stand above).
    void align_covers(bool on) { this->covers_first = on; }

  private:
    bool covers_first = false;
    using Data = std::shared_ptr<const homebrew_flow::Loaded>;

    // Reads the next one not read yet and shows what there is; false when each was.
    bool load_next();
    void take();   // what was read of them
    void rebuild();
    void open_asked();
    GameTile* make_tile(size_t index);
    void open_item(size_t index);
    void install(const Data& from, size_t index);
    void remove(const std::string& id);
    void check_data(const Data& from, size_t index);
    // The entries with an update, installed one after the other.
    void update_all();
    void update_step(const Data& from, const std::shared_ptr<std::vector<size_t>>& todo, size_t at, size_t done);

    aurore::Box*   host;
    aurore::Label* status;
    ui::Alive      alive = ui::make_alive();

    std::vector<lantern_kit::Server>   servers;
    std::map<std::string, std::string> unread;   // those that could not be read, by id: in words
    std::set<std::string>              closed;   // of these, the ones in maintenance: read again when it is over
    std::string     query, built_key;
    std::string     wanted;   // open()'s, until the homebrew is read
    bool            installed_only = false, waiting = false;
    Order           order = Order::Name;
    size_t          shown_count = 0;
    Data                   data;
    std::vector<GameTile*> tiles;   // the tiles shown, in the order of `entries`
    std::vector<size_t>    entries; // theirs, as indexes in data->list.items
    int                    generation = 0;   // an icon on its way finds its tile gone
};
