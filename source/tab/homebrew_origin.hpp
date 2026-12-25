// homebrew_origin — where the Catalogue's homebrew is from: everywhere, one
// of the servers this console is signed in to, or one source (Bivouac and
// those added). Its sheet also adds a source and opens their list
// (activity/homebrew_sources); the order and the category are asked here too,
// for both looks.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <string>

#include "tab/homebrew_panel.hpp"

namespace homebrew_origin
{

// What the Catalogue shows, by its choices (tab/shelf_choice).
HomebrewPanel::What shown();
// The name of the one chosen, or "Everywhere"; with one place only, its own.
std::string text();
bool        one_chosen();

// `changed` once something else is chosen.
void pick(const std::function<void()>& changed);
void pick_order(const std::function<void()>& changed);
void pick_category(const std::function<void()>& changed);
std::string category_text();

}   // namespace homebrew_origin
