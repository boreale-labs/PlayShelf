// together — the catalogues of several servers read as one: each game once,
// with the packages every one of them has of it (the game on one, its update
// on another, an add-on on a third), and where each package comes from.
//
// Of a game several servers have, each package is there once: one base game
// (the newest), one update a version, one add-on an id (its newest version).
// Of two that do the same, the one this console can use, then the earlier
// server's; a package it cannot use at all is left out when another can be. A
// game only one server has stays as that server gives it.
//
// apart() is the other way to read them at once: every server's games one after
// the other, each as its server gives it, so a game two servers have is there
// twice.
//
// Only what each server lists is read here: what one hides from this console
// is not in its catalogue, so it is not in this one either.
//
// Plain C++ for the host tests (tests/library_together).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <functional>
#include <vector>

#include "library/catalog.hpp"
#include "library/titles.hpp"

namespace library
{

// Whether `a` and `b`, of two servers, can be taken one for the other: the same
// file (its SHA-256 and its size), or the same version of the same package in
// the same format. A `nup` is never one for an `nsz`: one is placed for a
// launcher, the other installed.
bool same_package(const Item& a, const Item& b);

// An item's place: which catalogue, and which of its items.
struct Origin
{
    size_t catalogue = 0, item = 0;
};

struct Shelf
{
    const Catalog*            catalog = nullptr;
    const std::vector<Title>* titles = nullptr;   // group_titles(*catalog)
};

struct OneShelf
{
    Catalog             catalog;   // items and sheets; a server's sections and words stay its own
    std::vector<Title>  titles;
    std::vector<Origin> from;      // by item: its own
    std::vector<size_t> first;     // by title: the first catalogue that has it
};

// `use`: how well this console can use a package, 0 for not at all.
OneShelf together(const std::vector<Shelf>& shelves, const std::function<int(const Item&)>& use);

// The titles of the first catalogue, then those of the next: `first` says whose each is.
OneShelf apart(const std::vector<Shelf>& shelves);
// The place of `title` in its own catalogue, of apart()'s `first`.
size_t place_apart(const std::vector<size_t>& first, size_t title);

}   // namespace library
