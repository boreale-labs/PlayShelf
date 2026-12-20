// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/sidebar_logic.hpp"

#include <algorithm>

#include "util/config.hpp"

namespace sidebar_logic
{

bool hideable(const std::string& id)
{
    for (const char* t : config::HIDEABLE_TABS)
        if (id == t) return true;
    return false;
}

bool is_hidden(const std::vector<std::string>& hidden, const std::string& id)
{
    return std::find(hidden.begin(), hidden.end(), id) != hidden.end();
}

std::vector<std::string> set_hidden(const std::vector<std::string>& hidden, const std::string& id, bool hide)
{
    std::vector<std::string> out;
    for (const char* t : config::HIDEABLE_TABS) {
        const bool now = id == t ? hide : is_hidden(hidden, t);
        if (now) out.push_back(t);
    }
    return out;
}

std::string start_tab(const std::string& start, const std::vector<std::string>& hidden)
{
    return is_hidden(hidden, start) && hideable(start) ? "home" : start;
}

std::vector<bool> layout(const std::vector<Entry>& entries)
{
    std::vector<bool> out(entries.size(), true);
    bool before = false;   // a shown tab above
    for (size_t i = 0; i < entries.size(); i++) {
        if (!entries[i].separator) {
            out[i] = entries[i].shown;
            before |= entries[i].shown;
            continue;
        }
        bool after = false;
        for (size_t j = i + 1; j < entries.size() && !entries[j].separator; j++) after |= entries[j].shown;
        out[i] = before && after;
    }
    return out;
}

}   // namespace sidebar_logic
