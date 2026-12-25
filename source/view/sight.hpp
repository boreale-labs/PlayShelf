// sight — where a scrolled page stands while its content is made again. The
// new views go in before the old ones leave, so that the focus never falls out
// of the page, and Aurore scrolls to where they are in between: past the end
// once the old ones are gone. It goes back to where it was, `shown` in view.
// UI thread only.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <algorithm>
#include <memory>

#include <aurore.hpp>

#include "ui/ui.hpp"

class Sight
{
  public:
    // Before anything changes in `content`, a view of the scrolled page.
    explicit Sight(aurore::View* content)
    {
        this->frame = frame_of(content);
        if (this->frame) this->offset = this->frame->getContentOffsetY();
    }

    // Once the old views are gone; `alive`: the page's. `shown` may be null, and
    // gone by the time this runs: the page may be made again before that.
    void restore(const ui::Alive& alive, aurore::View* shown) const
    {
        if (!this->frame) return;
        const std::weak_ptr<void> still = shown ? shown->aliveToken() : std::weak_ptr<void>();
        aurore::sync(ui::guarded(alive, [frame = this->frame, offset = this->offset, shown, still]() {
            if (shown && still.expired()) return;   // the later one restores its own
            float to = offset;
            if (shown) {
                const float top = shown->getY() - frame->getY() + frame->getContentOffsetY(), bottom = top + shown->getHeight();
                to = std::max(to, bottom + MARGIN - frame->getHeight());
                if (top - MARGIN < to) to = std::max(0.0f, top - MARGIN);
                if (bottom + MARGIN <= frame->getHeight() && offset <= 0) to = 0;   // the page's top, when it is all there
            }
            frame->setContentOffsetY(to, false);
        }));
    }

    // The page's top, for `shown`, its first line, when both fit.
    static void top(aurore::View* shown)
    {
        aurore::ScrollingFrame* frame = frame_of(shown);
        if (frame && shown->getY() - frame->getY() + frame->getContentOffsetY() + shown->getHeight() + MARGIN <= frame->getHeight()) frame->setContentOffsetY(0, true);
    }

  private:
    static aurore::ScrollingFrame* frame_of(aurore::View* view)
    {
        aurore::ScrollingFrame* found = nullptr;
        for (; view && !found; view = view->hasParent() ? view->getParent() : nullptr) found = dynamic_cast<aurore::ScrollingFrame*>(view);
        return found;
    }

    static constexpr float MARGIN = 24;

    aurore::ScrollingFrame* frame = nullptr;
    float                   offset = 0;
};
