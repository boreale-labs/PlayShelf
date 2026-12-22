// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/critical_section.hpp"
#include "action/install_flow.hpp"
#include "kit_text.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <format>
#include <aurore.hpp>
#include <map>
#include <memory>

#include "action/download_flow.hpp"
#include "action/download_job.hpp"

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/cadran_modal.hpp>

#include "action/rebuilt.hpp"
#include "install/console_core.hpp"
#include "install/http_source.hpp"
#include "install/installer.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/title_id.hpp"

using namespace aurore::literals;

namespace install_flow
{
namespace
{
std::string s_last_url = "https://";

// A package to install: its name as shown, its address, the headers sent
// with each request and the pin of its server's key ("" for the CA store).
struct Package
{
    std::string              name, url;
    std::vector<std::string> headers;
    std::string              pin;
};

std::string mb_text(uint64_t bytes)
{
    std::string text = std::format("{:.1f}", (double)bytes / (1024.0 * 1024.0));
    const size_t dot = text.find('.');
    if (dot != std::string::npos) text.replace(dot, 1, kit_text::str("games/decimal_mark"));
    return text;
}

// What an install under way shows: no dialog, the header's pill (with the
// downloads', through download_flow::show_pill) says what is written and how
// far. The install's thread sets `percent` and `cancelled` is read by it between
// pieces; everything else is touched on the UI thread only.
struct Active
{
    std::string       name;
    std::atomic<int>  percent{-1};
    std::atomic<bool> cancelled{false};
    int               shown = 0;   // the percent the pill shows (UI thread)
    bool              writing = false;   // the package is read: the pill shows its percent
};
std::shared_ptr<Active> s_active;

// From the install's thread: at most one change a percent reaches the pill.
void written(const std::shared_ptr<Active>& a, uint64_t done, uint64_t total)
{
    const int now = total ? (int)std::min<uint64_t>(100, done * 100 / total) : 0;
    if (now == a->percent.exchange(now)) return;
    klog::verbose("install", "progress {}% ({} / {} byte(s))", now, done, total);
    aurore::sync([a, now]() {
        a->shown = now;
        a->writing = true;
        if (s_active == a) download_flow::show_pill();
    });
}

// The package's name, from its address: what follows the last "/".
std::string name_of(const std::string& url)
{
    const size_t slash = url.find_last_of('/');
    std::string  name = slash == std::string::npos ? url : url.substr(slash + 1);
    const size_t query = name.find('?');
    if (query != std::string::npos) name.resize(query);
    return name.empty() ? url : name;
}

struct Outcome
{
    bool        ok = false;
    bool        unsigned_content = false;   // stopped by SignaturePolicy::Require
    bool        compressed_content = false; // ... at a content stored compressed (a rebuilt game)
    std::map<uint64_t, bool> programs;      // the program NCAs written, by base game: true for a rebuilt one
    std::string why;
    std::string titles;    // "0100…0000, 0100…0800"
    uint64_t    written = 0;
};

Outcome install_one(const Package& p, install::SignaturePolicy policy, const std::shared_ptr<Active>& active)
{
    using namespace install;
    Outcome    out;
    const auto t_start = std::chrono::steady_clock::now();
    klog::debug("install", "install_one: {}, {} header(s), pinned {}, policy {}", klog::url_label(p.url),
                p.headers.size(),
                !p.pin.empty(), policy == SignaturePolicy::Require ? "require" : "off");
    HttpSource src(p.url, p.headers, &active->cancelled, p.pin, download_job::connections_here());
    if (const Done opened = src.open(); !opened) {
        klog::warn("install", "source not opened: {}", opened.error());
        out.why = opened.error();
        return out;
    }
    klog::debug("install", "source opened: {} byte(s)", src.size());
    const auto pkg = package_open(src);
    if (!pkg) {
        klog::warn("install", "package not opened: {}", pkg.error());
        out.why = pkg.error();
        return out;
    }
    CoreConsole console(CoreStorage_Sd);
    if (!console.ok()) {
        klog::warn("install", "console storage not available: {}", console.error());
        out.why = console.error();
        return out;
    }
    const auto keys = core_keys();
    if (!keys) {
        klog::warn("install", "keys not available: {}", keys.error());
        out.why = keys.error();
        return out;
    }
    InstallCallbacks cb;
    cb.cancel = &active->cancelled;
    cb.progress = [&active](uint64_t done, uint64_t total, const std::string&) { written(active, done, total); };
    Installer inst(src, *pkg, console, *keys, InstallOptions{policy, false}, cb);
    if (const Done prepared = inst.prepare(); !prepared) {
        klog::warn("install", "install not prepared: {}", prepared.error());
        out.why = prepared.error();
        return out;
    }
    for (const TitlePlan& t : inst.plan())
        out.titles += (out.titles.empty() ? "" : ", ") + title_id::text(t.meta.title_id);
    klog::debug("install", "plan: {} title(s) [{}], {} byte(s) to write", inst.plan().size(), out.titles,
                inst.bytes_to_write());
    written(active, 0, inst.bytes_to_write());
    const aurore::CpuBoostGuard boost(config::get().cpu_boost);   // let go on every way out of the scope
    klog::debug("install", "cpu boost {}, {} holder(s)", config::get().cpu_boost ? "on" : "off (setting)",
                aurore::Application::getCpuBoostHolders());
    const Done ran = inst.run();
    out.ok = ran.has_value();
    if (!ran) out.why = ran.error();
    out.unsigned_content = !out.ok && out.why.contains("not signed by Nintendo");
    out.compressed_content = out.unsigned_content && inst.stopped_at_compressed();
    if (out.ok) out.programs = inst.programs();
    out.written = inst.bytes_to_write();
    klog::debug("install", "install_one {}: {} byte(s), {} ms", out.ok ? "ok" : out.why, out.written,
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t_start).count());
    if (out.unsigned_content) klog::info("install", "stopped at content not signed by Nintendo (compressed {})",
                                         out.compressed_content);
    return out;
}

// `package` in the background, `policy` for it: the pill follows it, a toast ends it.
void run(const Package& package, install::SignaturePolicy policy)
{
    if (s_active) {
        klog::info("install", "run: an install is already under way ({})", s_active->name);
        ui::notify("pulka/install/busy_install"_i18n, ui::Toast::Refused);
        return;
    }
    if (!download_flow::live().id.empty()) {
        klog::info("install", "run: refused, a download is installing");
        ui::notify("pulka/install/busy_downloads"_i18n, ui::Toast::Refused);
        return;
    }
    klog::info("install", "installing {}, policy {}", package.name,
               policy == install::SignaturePolicy::Require ? "require" : "off");
    auto active = std::make_shared<Active>();
    active->name = package.name;
    s_active = active;
    download_flow::show_pill();
    ui::notify(aurore::getStr("pulka/install/started", package.name), ui::Toast::Done);
    ui::in_background("install", [package, policy, active]() {
        critical_section::Guard critical("install");   // HOME blocked and the exit held back while this writes
        const Outcome o = install_one(package, policy, active);
        if (o.ok) aurore::Logger::info("install: {} installed ({} bytes)", package.name, o.written);
        aurore::sync([package, o, active]() {
            const bool cancelled = active->cancelled.load();
            s_active.reset();
            klog::debug("install", "install ended: cancelled {}, ok {}", cancelled, o.ok);
            if (o.ok) {
                klog::info("install", "{} installed, {} byte(s)", package.name, o.written);
                rebuilt::note(o.programs);
                ui::notify(aurore::getStr("pulka/install/done_toast", package.name, mb_text(o.written)), ui::Toast::Done);
            } else if (cancelled) {
                klog::info("install", "install cancelled");
                ui::notify("pulka/install/cancelled"_i18n);
            } else if (o.unsigned_content) {
                klog::info("install", "asking to go on without a Nintendo signature");
                // A content stored compressed and not signed by Nintendo is a game rebuilt
                // for the console's own compression: the body says what that costs.
                ui::confirm(o.compressed_content ? aurore::getStr("pulka/install/rebuilt_body", o.why)
                                                 : aurore::getStr("pulka/install/unsigned_body", o.why),
                            "pulka/install/unsigned_confirm"_i18n,
                            [package]() { run(package, install::SignaturePolicy::Off); });
            } else {
                klog::error("install", "{} failed: {}", package.name, o.why);
                aurore::Logger::warning("install: {} failed: {}", package.name, o.why);
                ui::error(aurore::getStr("pulka/install/failed", package.name), o.why);
            }
            download_flow::kick();   // the pill, and the queue waiting for the install
        });
    });
}
}   // namespace

void from_url()
{
    klog::debug("install", "from_url asked");
    if (ui::refuse_read_only()) {
        klog::info("install", "from_url refused: read-only mode");
        return;
    }
    if (s_active) {
        klog::debug("install", "from_url: an install is under way, asking to cancel it");
        cancel_ask();
        return;
    }
    ui::prompt_text("pulka/install/url_header"_i18n, s_last_url, 1024, [](const std::string& url) {
        if (!url.starts_with("https://") || url.size() <= 8) {
            klog::warn("install", "address refused: not https ({} char(s))", url.size());
            ui::error("pulka/install/https_only"_i18n);
            return;
        }
        s_last_url = url;
        klog::info("install", "install from an address: {}", klog::url_label(url));
        run(Package{ name_of(url), url, {}, "" }, install::SignaturePolicy::Require);
    });
}

bool busy()
{
    return s_active != nullptr;
}

std::string summary()
{
    if (!s_active) return "";
    if (!s_active->writing) return aurore::getStr("pulka/install/pill_preparing", s_active->name);
    return aurore::getStr("pulka/install/pill", s_active->name, s_active->shown);
}

void cancel_ask()
{
    if (!s_active) return;
    const std::shared_ptr<Active> active = s_active;
    ui::confirm(aurore::getStr("pulka/install/cancel_body", active->name), "pulka/install/cancel_confirm"_i18n,
                [active]() {
                    if (s_active != active) return;   // it ended meanwhile
                    klog::info("install", "cancel asked");
                    active->cancelled = true;
                });
}

}   // namespace install_flow
