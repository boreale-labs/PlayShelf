// CoverRow — games side by side, their covers only, for the main screen of the
// "horizon" look (activity/shore_play): the one chosen is large, always at the
// left, and holds the focus; the others wait at its right and slide as ◀ ▶ (or a
// swipe, or a touch on one) choose another. It stands for the whole row: one
// focus, no scrolling. A last tile may say what else there is.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <aurore.hpp>

#include "action/library_icons.hpp"

class CoverRow : public aurore::Box
{
  public:
    static constexpr float LARGE = 184, SMALL = 144;   // a cover's side, chosen or not
    static constexpr float NEXT  = 214;                // where the covers after it begin

    struct Cover
    {
        uint64_t                                 id = 0;    // its game: a picture shown already is kept
        std::function<void(library_icons::Done)> picture;   // asks for it
        bool                                     dot = false;   // something to get: a light on its corner
    };

    CoverRow();
    ~CoverRow() override;

    // The covers, the chosen one `at`. `more` and `more_text`: the last tile's, "" for none.
    void set(std::vector<Cover> covers, size_t at, const std::string& more, const std::string& more_text);
    size_t chosen() const { return this->at; }
    // The last tile is the one chosen.
    bool   on_more() const { return this->at >= this->tiles.size(); }

    std::function<void()> on_choose;   // another one is
    std::function<void()> on_open;     // A, or a touch, on the chosen one

    // False at an end: the focus shakes there.
    bool step(int by);

    void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style,
              aurore::FrameContext* ctx) override;

  private:
    struct Tile
    {
        uint64_t id = 0;
        int  texture = 0;
        int  wide = 0, high = 0;
        bool dot = false;
        aurore::Time since = 0;   // its picture arrived then
    };

    struct Spot
    {
        float x, side, alpha;
    };

    static Spot spot(float from_chosen);   // of a cover, by its distance from the chosen one
    size_t count() const { return this->tiles.size() + (this->has_more ? 1 : 0); }
    void   choose(size_t which);
    void   touch(float x);
    void   free_pictures();
    void   place_more(float where);

    std::vector<Tile>     tiles;
    size_t                at       = 0;
    bool                  has_more = false;
    aurore::Animatable    where{ 0 };      // `at`, on its way
    float                 swiped   = 0;
    aurore::Box*          lead     = nullptr;   // the chosen one's place: the focus
    aurore::Box*          more     = nullptr;
    aurore::Label*        more_count = nullptr;
    aurore::Label*        more_words = nullptr;
    std::shared_ptr<int>  generation = std::make_shared<int>(0);   // of the pictures asked
};
