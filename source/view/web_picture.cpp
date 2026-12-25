// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "view/web_picture.hpp"

#include "action/library_icons.hpp"
#include "ui/ui.hpp"
#include "view/cover_placeholder.hpp"

WebPicture::WebPicture(float width, float height, float radius, float glyph, const std::string& url) : aurore::Box(aurore::Axis::ROW)
{
    this->setWidth(width);
    this->setHeight(height);
    this->setShrink(0);
    this->setCornerRadius(radius);
    this->setThemeColor("backgroundColor", "cadran/well");
    if (glyph > 0) this->addView(this->empty = new CoverPlaceholder(width, glyph, radius));
    this->image = new aurore::Image();
    this->image->setWidth(width);
    this->image->setHeight(height);
    this->image->setCornerRadius(radius);
    this->image->setScalingType(aurore::ImageScalingType::FIT);
    this->image->setVisibility(aurore::Visibility::GONE);
    this->addView(this->image);
    if (url.empty()) return;
    library_icons::picture(url, (int)(width * 1.5f), (int)(height * 1.5f), [this, weak = std::weak_ptr(this->alive)](const library_icons::Picture& p) {
        const auto held = weak.lock();
        if (!held || !*held || !p || !library_icons::show(this->image, p)) return;
        this->image->setVisibility(aurore::Visibility::VISIBLE);
        if (this->empty) this->empty->setVisibility(aurore::Visibility::GONE);
    });
}

WebPicture::~WebPicture() { *this->alive = false; }
