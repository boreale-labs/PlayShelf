// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "tab/shelf_choice.hpp"

#include <aurore.hpp>

using namespace aurore::literals;

namespace shelf_choice
{

namespace
{
constexpr const char* LIBRARY_WORDS[] = { "name", "publisher", "newest", "to_get_first", "most_played", "recently_played", "best_known",
                                          "best_reviewed", "best_rated" };   // then the largest, said as in the Catalogue
constexpr const char* CATALOGUE_WORDS[CATALOGUE_ORDERS] = { "name", "newest", "largest", "publisher", "best_known", "best_reviewed", "best_rated",
                                                            "shelves", "section" };
constexpr const char* HOMEBREW_WORDS[HOMEBREW_ORDERS] = { "name", "updates", "largest", "best_level", "newest" };
}   // namespace

std::string order_text(Order order)
{
    if (order == Order::Largest) return "pulka/library/sort_values/largest"_i18n;
    return aurore::getStr(std::string("pulka/installed/order_values/") + LIBRARY_WORDS[(size_t)order]);
}

std::string catalogue_order_text(size_t order)
{
    return aurore::getStr(std::string("pulka/library/sort_values/") + CATALOGUE_WORDS[order]);
}

std::string homebrew_order_text(size_t order)
{
    return aurore::getStr(std::string("pulka/library/sort_values/") + HOMEBREW_WORDS[order]);
}

library::Sort sort_of(size_t order)
{
    if (order == IN_SECTION) return library::Sort::Section;
    return order == SHELVES ? library::Sort::Name : (library::Sort)order;
}

void Catalogue::choose_section(const std::string& id)
{
    this->section = id;
    if (!id.empty()) this->order = IN_SECTION;
    else if (this->order == IN_SECTION) this->order = 0;
}

Library& library()
{
    static Library chosen;
    return chosen;
}

Catalogue& catalogue()
{
    static Catalogue chosen;
    return chosen;
}

}   // namespace shelf_choice
