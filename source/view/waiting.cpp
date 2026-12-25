// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "view/waiting.hpp"

#include <utility>

#include "ui/ui.hpp"
#include "util/klog.hpp"

namespace
{
constexpr long PATIENCE_MS = 250;   // under it, nothing is said
constexpr long AGAIN_MS = 30;
}   // namespace

void close_opened(aurore::Dialog* dialog, std::function<void()> then)
{
    if (!aurore::Application::isInputBlocks()) return dialog->close(std::move(then));
    klog::verbose("waiting", "a dialog still opens: closed after");
    aurore::delay(AGAIN_MS, [dialog, then = std::move(then)]() mutable { close_opened(dialog, std::move(then)); });
}

std::shared_ptr<Waiting> Waiting::now(const std::string& text)
{
    auto made = std::make_shared<Waiting>();
    made->open(text);
    return made;
}

std::shared_ptr<Waiting> Waiting::soon(const std::string& text)
{
    auto made = std::make_shared<Waiting>();
    made->pending = true;
    aurore::Application::blockInputs();
    aurore::delay(PATIENCE_MS, [made, text]() {
        if (!made->pending) return;
        made->pending = false;
        aurore::Application::unblockInputs();
        klog::debug("waiting", "it takes a moment: \"{}\"", text);
        made->open(text);
    });
    return made;
}

void Waiting::open(const std::string& text)
{
    this->dialog = ui::dialog(text);
    this->dialog->open();
}

void Waiting::close(std::function<void()> then)
{
    if (this->pending) {
        this->pending = false;
        aurore::Application::unblockInputs();
        return then();
    }
    if (aurore::Dialog* shown = std::exchange(this->dialog, nullptr)) close_opened(shown, std::move(then));
}
