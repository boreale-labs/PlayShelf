// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "view/type_to_find.hpp"

#include "util/klog.hpp"

namespace
{
constexpr int NO_FIELD_MS = 1000;   // between two letters, where the profile would show a field

aurore::TypeAheadSpec spec()
{
    using Mode = aurore::TypeAheadSpec::Mode;
    aurore::TypeAheadSpec s = aurore::Application::getTypeAhead();
    if (s.mode == Mode::FIELD || s.mode == Mode::FILTER) s = { .mode = Mode::PREFIX, .timeout = NO_FIELD_MS };
    return s;
}

int64_t now_ms()
{
    return aurore::getCPUTimeUsec() / 1000;
}
}   // namespace

bool TypeToFind::takesTyping()
{
    return spec().mode != aurore::TypeAheadSpec::Mode::NONE && this->find_rows().count > 0;
}

bool TypeToFind::isTyping()
{
    return this->search.isActive(spec(), now_ms());
}

bool TypeToFind::typed(const std::string& character)
{
    const Rows rows = this->find_rows();
    const int  at = this->search.type(spec(), character, now_ms(), rows.count, rows.current, rows.text);
    // What is typed may be private: its length only.
    klog::debug("find", "{} byte(s) typed, row {} of {}", this->search.getText().size(), at, rows.count);
    if (at < 0) return false;
    aurore::View* view = rows.view(at);
    if (!view) return false;
    aurore::Application::giveFocus(view);
    return true;
}
