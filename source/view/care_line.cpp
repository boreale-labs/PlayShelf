// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "view/care_line.hpp"

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/view/cadran_icon.hpp>

#include "ui/ui.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;
using source_words::Care;
namespace kit = cadran::kit;

namespace care_line
{

void open(const std::string& name, const std::vector<Care>& all)
{
    klog::info("sources", "what to know of {}: {} thing(s)", name, all.size());
    std::vector<ui::CheckLine> lines;
    for (const Care& one : all) lines.push_back({ ui::Check::Info, one.text + (one.more.empty() ? "" : "\n" + one.more) });
    aurore::Dialog* dialog = ui::box_dialog(ui::checklist_body("pulka/sources/before"_i18n, lines, "", name));
    dialog->addButton("hints/ok"_i18n, []() {});
    dialog->open();
}

aurore::Box* row(const std::string& name, const std::vector<Care>& all, int lines)
{
    constexpr float SIZE = 18, LINE = 1.25f;
    auto*           box = new aurore::Box(aurore::Axis::ROW);
    box->setId("care");
    box->setFocusable(true);
    box->setAlignItems(aurore::AlignItems::CENTER);
    box->setPadding(aurore::dp(12), aurore::dp(12), aurore::dp(12), aurore::dp(16));
    box->setCornerRadius(aurore::dp(14));
    box->setHighlightCornerRadius(aurore::dp(16));
    box->setThemeColor("backgroundColor", "cadran/surf2");
    auto* said = new aurore::Box(aurore::Axis::COLUMN);
    said->setGrow(1);
    said->setWidth(0);
    aurore::Label* first = kit::label(all.front().text, SIZE, "cadran/text");
    first->setShrinkToFit(false);
    first->setSingleLine(false);
    first->setLineHeight(LINE);
    first->setMaxHeight(aurore::dp(SIZE * LINE * aurore::Label::getFontScale() * (float)lines + 2));
    said->addView(first);
    if (all.size() > 1) {
        aurore::Label* others = kit::label(aurore::getStr("pulka/sources/more_paths", all.size() - 1), 16, "cadran/text2");
        others->setMarginTop(aurore::dp(4));
        said->addView(others);
    }
    box->addView(said);
    CadranIcon* mark = kit::icon("chevron-right", 18, "cadran/text2");
    mark->setMarginLeft(aurore::dp(10));
    mark->setShrink(0);
    box->addView(mark);
    box->registerClickAction([name, all](aurore::View*) {
        open(name, all);
        return true;
    });
    box->addGestureRecognizer(new aurore::TapGestureRecognizer(box));
    return box;
}

}   // namespace care_line
