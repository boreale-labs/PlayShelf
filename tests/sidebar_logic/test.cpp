// Host tests for source/action/sidebar_logic.cpp: which tabs can be hidden,
// the list kept in order and without strangers, the start tab when it is
// hidden, and the separators left with nothing after them.
#include "check.h"

#include "action/sidebar_logic.hpp"

using namespace sidebar_logic;
using V = std::vector<std::string>;

int main()
{
    CHECK(hideable("library") && hideable("downloads") && hideable("about"));
    CHECK(!hideable("home") && !hideable("preferences"));   // where it opens, where it comes back
    CHECK(!hideable("") && !hideable("clock") && !hideable("Library") && !hideable("dashboard"));

    // Hidden or shown again, in the sidebar's order, once each.
    V h = set_hidden({}, "downloads", true);
    h = set_hidden(h, "library", true);
    h = set_hidden(h, "downloads", true);
    CHECK(h == V({ "library", "downloads" }));
    CHECK(is_hidden(h, "library") && !is_hidden(h, "catalogue"));
    CHECK(set_hidden(h, "library", false) == V({ "downloads" }));
    CHECK(set_hidden(h, "library", false) == set_hidden(set_hidden(h, "library", false), "library", false));
    // Home and Preferences can never be hidden, nor an unknown tab.
    CHECK(set_hidden(h, "home", true) == h);
    CHECK(set_hidden(h, "preferences", true) == h);
    CHECK(set_hidden(h, "nowhere", true) == h);
    // A list from a file with strangers and a different order comes out clean.
    CHECK(set_hidden({ "about", "home", "catalogue", "catalogue", "x" }, "downloads", false) == V({ "catalogue", "about" }));

    // Starting on a hidden tab starts on Home.
    CHECK(start_tab("library", { "library" }) == "home");
    CHECK(start_tab("library", { "about" }) == "library");
    CHECK(start_tab("preferences", { "preferences" }) == "preferences");
    CHECK(start_tab("home", {}) == "home");

    // PlayShelf's sidebar: Home, Library, Catalogue, Downloads | Preferences, About.
    auto tab = [](bool shown) { return Entry{ false, shown }; };
    const Entry sep{ true, true };
    std::vector<Entry> all = { tab(true), tab(true), tab(true), tab(true), sep, tab(true), tab(true) };
    CHECK(layout(all) == std::vector<bool>(7, true));

    // The three tabs above the separator hidden: Home still stands, so the separator stays.
    auto some = all;
    for (int i : { 1, 2, 3 }) some[i].shown = false;
    auto out = layout(some);
    CHECK(out[0] && !out[1] && !out[2] && !out[3] && out[4] && out[5] && out[6]);

    // Preferences' group hidden too (About): the separator keeps Preferences.
    some[6].shown = false;
    out = layout(some);
    CHECK(out[4] && out[5] && !out[6]);

    // Nothing shown before the separator: it goes, so Preferences does not start with a line.
    CHECK(layout({ tab(false), sep, tab(true) }) == std::vector<bool>({ false, false, true }));
    // Nothing after it: it goes too.
    CHECK(layout({ tab(true), sep, tab(false) }) == std::vector<bool>({ true, false, false }));

    // Nothing at all above a separator: it is not shown first.
    CHECK(layout({ sep, tab(true) }) == std::vector<bool>({ false, true }));
    CHECK(layout({}).empty());
    return CHECK_DONE("sidebar_logic tests passed");
}
