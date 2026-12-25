// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "homebrew/install.hpp"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <set>
#include <fcntl.h>
#include <unistd.h>

#include <aurore/extern/nlohmann/json.hpp>

#include "saves/archive.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"
#include "util/sha256.hpp"

namespace homebrew
{

namespace
{
constexpr int    SCHEMA = 1;
constexpr size_t MAX_FILES = 4096;   // SPEC.md § 13: a manifest's entries

std::string str(const lantern::String& s) { return std::string(s.data(), s.size()); }

// A file's size and SHA-256 (hex), read in blocks; false when unreadable.
bool hash_file(const std::string& path, uint64_t* size, std::string* hex)
{
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) {
        klog::warn("homebrew", "hash: file cannot be opened (errno {})", errno);
        return false;
    }
    Sha256         h;
    uint8_t        buf[64 * 1024];
    uint64_t       total = 0;
    size_t         n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) {
        h.update(std::span<const uint8_t>(buf, n));
        total += n;
    }
    const bool ok = !std::ferror(f);
    std::fclose(f);
    *size = total;
    *hex = h.hex();
    klog::verbose("homebrew", "hash: {} bytes read, ok={}", total, ok);
    return ok;
}

// What the program at `path` was built for, from its first bytes.
Built read_built(const std::string& path)
{
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) {
        klog::warn("homebrew", "console check: file cannot be opened (errno {})", errno);
        return Built::Unknown;
    }
    std::vector<uint8_t> head(PROGRAM_HEAD);
    head.resize(std::fread(head.data(), 1, head.size(), f));
    std::fclose(f);
    return built_for(head);
}

bool copy_file(const std::string& from, const std::string& to)
{
    FILE* in = std::fopen(from.c_str(), "rb");
    if (!in) {
        klog::warn("homebrew", "copy: source cannot be opened (errno {})", errno);
        return false;
    }
    // Owner-writable only (fopen would ask for 0666).
    const int out_fd = ::open(to.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    FILE*     out = out_fd >= 0 ? ::fdopen(out_fd, "wb") : nullptr;
    if (!out && out_fd >= 0) ::close(out_fd);
    if (!out) {
        klog::warn("homebrew", "copy: target cannot be opened (errno {})", errno);
        std::fclose(in);
        return false;
    }
    char   buf[64 * 1024];
    size_t n;
    bool   ok = true;
    while (ok && (n = std::fread(buf, 1, sizeof buf, in)) > 0) ok = std::fwrite(buf, 1, n, out) == n;
    ok = ok && !std::ferror(in);
    std::fclose(in);
    return std::fclose(out) == 0 && ok;
}

std::string parent_of(const std::string& path)
{
    const size_t slash = path.find_last_of('/');
    return slash == std::string::npos ? "" : path.substr(0, slash);
}

std::string join(const std::string& root, const std::string& path)
{
    std::string r = root;
    while (!r.empty() && r.back() == '/') r.pop_back();
    return r + (path.empty() || path[0] != '/' ? "/" : "") + path;
}

// `from` made the file at `to`, replacing one that is there.
bool put_in_place(const std::string& from, const std::string& to, std::string* why)
{
    if (!paths::ensure_dir(parent_of(to))) {
        *why = "a folder could not be made for " + to;
        klog::warn("homebrew", "{}", *why);
        return false;
    }
    std::string e;
    if (!paths::replace_file(to, from, "", &e)) {
        *why = "could not write " + to + (e.empty() ? "" : ": " + e);
        klog::warn("homebrew", "{}", *why);
        return false;
    }
    klog::verbose("homebrew", "placed {}", to);
    return true;
}
// A file of settings, the user's as much as the program's.
bool is_settings(const std::string& path) { return path.starts_with("/config/"); }

bool same_path(const std::string& a, const std::string& b)
{
    return std::ranges::equal(a, b, [](unsigned char x, unsigned char y) { return std::tolower(x) == std::tolower(y); });
}
}   // namespace

std::string key_of(const std::string& source, const std::string& id)
{
    return source.empty() ? id : source + "#" + id;
}

bool Book::load(const std::string& path)
{
    this->records.clear();
    this->newer = false;
    std::string text;
    if (!paths::read_file(path, text)) {
        klog::debug("homebrew", "book: none yet");
        return true;   // none yet
    }
    const auto doc = nlohmann::json::parse(text, nullptr, false);
    if (!doc.is_object() || !doc.contains("schema") || !doc["schema"].is_number_integer()) {
        klog::warn("homebrew", "book: homebrew.json unreadable ({} bytes)", text.size());
        return false;
    }
    if (doc["schema"].get<int>() > SCHEMA) {
        klog::warn("homebrew", "book: schema {} is newer than {}, left alone", doc["schema"].get<int>(), SCHEMA);
        this->newer = true;
        return true;
    }
    if (!doc.contains("installed") || !doc["installed"].is_array()) {
        klog::debug("homebrew", "book: no installed list");
        return true;
    }
    for (const auto& r : doc["installed"]) {
        if (!r.is_object() || !r.contains("id") || !r["id"].is_string() || this->records.size() >= MAX_RECORDS) continue;
        Record rec;
        rec.id = r["id"].get<std::string>();
        rec.version = r.value("version", std::string());
        rec.platform = r.value("platform", std::string());
        rec.server_uid = r.value("server", std::string());
        rec.source = r.value("source", std::string());
        rec.sha256 = r.value("sha256", std::string());
        rec.date = r.value("date", std::string());
        rec.name = r.value("name", std::string());
        rec.build = r.value("build", uint64_t(0));
        rec.pending = r.value("pending", false);
        if (r.contains("files") && r["files"].is_array())
            for (const auto& f : r["files"])
                if (f.is_string() && rec.files.size() < MAX_FILES) rec.files.push_back(f.get<std::string>());
        klog::verbose("homebrew", "book: {} v{} ({} files{})", rec.id, rec.version, rec.files.size(), rec.pending ? ", pending" : "");
        if (!rec.id.empty()) this->records[key_of(rec)] = std::move(rec);
    }
    klog::debug("homebrew", "book: {} installed records read", this->records.size());
    return true;
}

bool Book::save(const std::string& path) const
{
    if (this->newer) {
        klog::warn("homebrew", "book: save refused, the file is from a newer schema");
        return false;   // never over a newer schema
    }
    nlohmann::json list = nlohmann::json::array();
    for (const auto& [id, r] : this->records) {
        nlohmann::json j = { { "id", r.id }, { "version", r.version }, { "platform", r.platform }, { "server", r.server_uid },
                             { "build", r.build }, { "files", r.files } };
        for (const auto& [name, text] : { std::pair("source", &r.source), std::pair("sha256", &r.sha256), std::pair("date", &r.date), std::pair("name", &r.name) })
            if (!text->empty()) j[name] = *text;
        if (r.pending) j["pending"] = true;
        list.push_back(std::move(j));
    }
    nlohmann::json doc = { { "schema", SCHEMA }, { "installed", list } };
    const bool     ok = paths::atomic_write(path, doc.dump(1));
    if (ok) klog::debug("homebrew", "book: saved {} records", this->records.size());
    else klog::warn("homebrew", "book: save failed ({} records)", this->records.size());
    return ok;
}

const Record* Book::find(const std::string& key) const
{
    const auto it = this->records.find(key);
    return it == this->records.end() ? nullptr : &it->second;
}

void Book::put(const Record& record)
{
    const std::string key = key_of(record);
    if (this->records.size() < MAX_RECORDS || this->records.count(key)) {
        this->records[key] = record;
        klog::debug("homebrew", "book: {} v{} recorded ({} files, {} entries)", record.id, record.version, record.files.size(),
                    this->records.size());
    } else {
        klog::warn("homebrew", "book: record dropped, {} entries is the limit", MAX_RECORDS);
    }
}

void Book::erase(const std::string& key)
{
    const size_t gone = this->records.erase(key);
    klog::debug("homebrew", "book: {} erased ({} removed, {} left)", key, gone, this->records.size());
}

void Book::claim(const Record& record)
{
    const std::string self = key_of(record);
    std::erase_if(this->records, [&](auto& one) {
        auto& [key, r] = one;
        if (key == self || r.files.empty()) return false;
        const size_t gone = std::erase_if(r.files, [&](const std::string& f) {
            return std::ranges::any_of(record.files, [&](const std::string& mine) { return same_path(f, mine); });
        });
        if (gone) klog::info("homebrew", "book: {} file(s) of {} are now {}'s", gone, key, self);
        return gone > 0 && r.files.empty();
    });
}

void Book::source_moved(const std::string& from, const std::string& to)
{
    std::vector<Record> theirs;
    for (const auto& [key, r] : this->records)
        if (!from.empty() && r.source == from) theirs.push_back(r);
    for (Record& r : theirs) {
        this->records.erase(key_of(r));
        r.source = to;
        this->put(r);
    }
}

std::optional<Plan> plan_of(const lantern::Homebrew& entry, std::string* why)
{
    const auto refuse = [why](const std::string& said) {
        *why = said;
        return std::nullopt;
    };
    const auto pick = lantern::pick_package(entry, "");
    if (!pick) return refuse("no package fits this console: " + std::string(pick.error().detail()));
    const lantern::Package& package = **pick;
    const auto              made = lantern::plan_install(entry, package);
    if (!made) return refuse("refused: " + std::string(made.error().detail()));
    if (made->placement == lantern::Placement::system_installer) return refuse("this console has no installer for it");
    if (made->files.empty() || made->files.size() > MAX_FILES) return refuse("the package lists no file, or too many");
    Plan plan;
    plan.record.id = str(entry.id);
    plan.record.version = str(entry.version);
    plan.record.platform = str(entry.platform);
    plan.record.build = entry.build;
    const auto want = lantern::to_hex(package.sha256);
    plan.sha256 = std::string(want.data(), want.size());
    plan.size = package.size;
    plan.archive = made->placement != lantern::Placement::single_file;
    plan.complete = true;
    for (const auto& f : made->files) {
        const auto  digest = lantern::to_hex(f.sha256);
        const auto  path = str(f.path);
        plan.files.push_back({ path, plan.archive ? path.substr(1) : std::string(), std::string(digest.data(), digest.size()), f.size, f.needs_consent });   // "/switch/x" -> "switch/x"
        plan.record.files.push_back(path);
    }
    return plan;
}

namespace
{
bool announced(const std::string& package_file, uint64_t want_size, const std::string& want_sha256, std::string* why)
{
    uint64_t    size = 0;
    std::string hex;
    if (!hash_file(package_file, &size, &hex)) {
        *why = "the downloaded package could not be read";
        return false;
    }
    klog::debug("homebrew", "install: package hashed, {} bytes (announced {})", size, want_size);
    if (size == want_size && hex == want_sha256) return true;
    *why = NOT_ANNOUNCED;
    return false;
}
}   // namespace

std::optional<Plan> plan_of(const open_source::File& file, const std::string& id, const std::string& source, const std::string& package_file,
                            const std::string& sd_root, const Record* old, std::string* why)
{
    if (!file.installs()) {
        *why = "its source does not say where it goes";
        return std::nullopt;
    }
    if (!announced(package_file, file.size, file.sha256, why)) return std::nullopt;
    Plan plan;
    plan.record.id = id;
    plan.record.version = file.version;
    plan.record.platform = file.console;
    plan.record.source = source;
    plan.record.sha256 = file.sha256;
    plan.record.date = file.date;
    plan.sha256 = file.sha256;
    plan.size = file.size;
    plan.checked = true;
    plan.archive = file.install.how == open_source::Install::How::Archive;
    std::vector<Placed> files;
    if (!plan.archive) {
        const std::string to = "/" + file.install.to;
        if (!open_source::may_place(to)) {
            *why = "it would write " + to;
            return std::nullopt;
        }
        files.push_back({ to, "", "", file.size, false });
    } else {
        std::vector<save_archive::Entry> entries;
        if (!save_archive::read_entries(package_file, &entries, why)) {
            *why = "the archive is damaged: " + *why;
            return std::nullopt;
        }
        std::vector<std::string>        names;
        std::map<std::string, uint64_t> sizes;
        for (const auto& e : entries)
            if (!e.folder) {
                names.push_back(e.name);
                sizes[e.name] = e.size;
            }
        const auto to = open_source::places(file.install, names, why);
        if (to.empty()) return std::nullopt;
        for (const auto& [name, path] : to) files.push_back({ path, name, "", sizes[name], false });
    }
    if (files.size() > MAX_FILES) {
        *why = "the package lists too many files";
        return std::nullopt;
    }
    for (Placed& f : files) {
        const bool was_its = old && std::ranges::any_of(old->files, [&](const std::string& p) { return same_path(p, f.path); });
        if (is_settings(f.path) && paths::file_exists(join(sd_root, f.path))) {
            klog::debug("homebrew", "plan: {} is there already, kept{}", f.path, was_its ? "" : " and not its own");
            if (was_its) plan.record.files.push_back(f.path);
            continue;
        }
        f.asks = !was_its && open_source::asks(f.path);
        plan.record.files.push_back(f.path);
        plan.files.push_back(std::move(f));
    }
    if (plan.files.empty()) {
        *why = "the package holds nothing to place";
        return std::nullopt;
    }
    klog::debug("homebrew", "plan of {} v{}: {} files, {} listed, archive {}", id, file.version, plan.files.size(), plan.record.files.size(), plan.archive);
    return plan;
}

Outcome install(const lantern::Homebrew& entry, const std::string& package_file, const std::string& sd_root,
                const std::string& staging, const Record* old, const Consent& consent, const Begin& begin, const Suits& suits)
{
    std::string why;
    const auto  plan = plan_of(entry, &why);
    if (plan) return install(*plan, package_file, sd_root, staging, old, consent, begin, suits);
    klog::warn("homebrew", "install of {} v{} refused: {}", str(entry.id), str(entry.version), why);
    Outcome out;
    out.why = why;
    return out;
}

Outcome install(const Plan& plan, const std::string& package_file, const std::string& sd_root, const std::string& staging, const Record* old,
                const Consent& consent, const Begin& begin, const Suits& suits)
{
    Outcome out;
    const auto t0 = std::chrono::steady_clock::now();
    const auto fail = [&out](const std::string& why) {
        out.why = why;
        klog::warn("homebrew", "install failed: {}", why);
        return out;
    };
    klog::info("homebrew", "install: {} v{} ({} update)", plan.record.id, plan.record.version, old ? "an" : "no");
    klog::debug("homebrew", "install plan: {} files, archive {}", plan.files.size(), plan.archive);

    std::vector<std::string> asks;
    for (const Placed& f : plan.files)
        if (f.asks) asks.push_back(f.path);
    klog::debug("homebrew", "install: {} files need consent", asks.size());
    if (!asks.empty() && !(consent && consent(asks))) {
        out.declined = true;
        klog::info("homebrew", "install: declined by the user");
        return fail("declined");
    }

    std::string why;
    if (!plan.checked && !announced(package_file, plan.size, plan.sha256, &why)) return fail(why);

    out.record = plan.record;
    // Written down before the first file moves: a cut leaves a book that lists
    // every file either version may have put there.
    const auto note_pending = [&]() {
        if (!begin) return true;
        Record pending = out.record;
        pending.pending = true;
        if (old)
            for (const auto& p : old->files)
                if (std::find(pending.files.begin(), pending.files.end(), p) == pending.files.end()) pending.files.push_back(p);
        return begin(pending);
    };

    // Which console its programs are for: `at` is where each one's bytes are.
    const auto suited = [&](const std::vector<std::pair<std::string, std::string>>& files) {
        if (!suits) return true;
        std::vector<Built> programs;
        for (const auto& [path, at] : files)
            if (is_program(path)) {
                programs.push_back(read_built(at));
                klog::debug("homebrew", "install: {} is built for {}", path, name(programs.back()));
            }
        return suits(programs);
    };

    if (!plan.archive) {
        // A copy, so the package stays for a later retry; a fresh name beside the target.
        const std::string& path = plan.files[0].path;
        const std::string  target = join(sd_root, path);
        if (!suited({ { path, package_file } })) {
            out.declined = true;
            return fail("not for this console");
        }
        if (!paths::ensure_dir(parent_of(target))) return fail("a folder could not be made for " + target);
        const std::string part = target + ".part";
        if (!note_pending()) return fail("homebrew.json could not be written");
        if (!copy_file(package_file, part)) {
            std::remove(part.c_str());
            return fail("could not write " + target);
        }
        if (!put_in_place(part, target, &why)) {
            std::remove(part.c_str());
            return fail(why);
        }
        klog::debug("homebrew", "install: single file placed");
    } else {
        if (!save_archive::clear_dir(staging, &why) && paths::file_exists(staging)) return fail(why);
        if (!paths::ensure_dir(staging)) return fail("the staging folder could not be made");
        std::set<std::string> promised;
        for (const Placed& f : plan.files) promised.insert(f.name);
        if (plan.complete) {
            std::vector<save_archive::Entry> entries;
            if (!save_archive::read_entries(package_file, &entries, &why)) return fail("the archive is damaged: " + why);
            std::set<std::string> listed;
            for (const auto& e : entries)
                if (!e.folder) listed.insert(e.name);
            klog::debug("homebrew", "install: archive holds {} files, manifest lists {}", listed.size(), promised.size());
            if (listed != promised) return fail("the archive does not hold exactly the files its manifest lists");
        }
        if (!save_archive::unzip_to(package_file, staging, nullptr, nullptr, &why, [&](const std::string& name) { return promised.contains(name); }))
            return fail("unpacking failed: " + why);
        // Every file, as (path, where it was unpacked)
        std::vector<std::pair<std::string, std::string>> moves;
        for (const Placed& f : plan.files) {
            const std::string at = join(staging, f.name);
            // Without a digest of its own, the archive's CRC was checked, and the whole package's SHA-256 before it
            if (!f.sha256.empty()) {
                uint64_t    n = 0;
                std::string h;
                if (!hash_file(at, &n, &h) || n != f.size || h != f.sha256) return fail(f.name + " is not what the manifest says");
                klog::verbose("homebrew", "install: {} checked ({} bytes)", f.name, n);
            }
            moves.push_back({ f.path, at });
        }
        if (!suited(moves)) {
            (void)save_archive::clear_dir(staging, &why);
            out.declined = true;
            return fail("not for this console");
        }
        if (!note_pending()) return fail("homebrew.json could not be written");
        for (const auto& [path, from] : moves)
            if (!put_in_place(from, join(sd_root, path), &why)) return fail(why);
        (void)save_archive::clear_dir(staging, &why);
    }

    // What the old version wrote and this one does not.
    if (old)
        for (const auto& p : old->files) {
            if (std::ranges::any_of(out.record.files, [&](const std::string& now) { return same_path(now, p); })) continue;
            // From a source, settings stay the user's
            if (!plan.record.source.empty() && is_settings(p)) {
                out.record.files.push_back(p);
                continue;
            }
            if (std::remove(join(sd_root, p).c_str()) == 0) {
                out.removed.push_back(p);
                klog::verbose("homebrew", "install: old file {} removed", p);
            }
        }
    out.ok = true;
    klog::info("homebrew", "install: {} v{} done, {} files, {} old ones removed, {} ms", out.record.id, out.record.version,
               out.record.files.size(), out.removed.size(), (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
    return out;
}

void sweep_leftovers(const Book& book, const std::string& sd_root, const std::string& staging, const std::string& package_file)
{
    klog::debug("homebrew", "sweep: leftovers of an interrupted install");
    std::remove(package_file.c_str());
    std::string why;
    (void)save_archive::clear_dir(staging, &why);
    ::rmdir(staging.c_str());
    for (const auto& [id, r] : book.all())
        for (const auto& p : r.files) std::remove((join(sd_root, p) + ".part").c_str());
}

std::vector<std::string> uninstall(const Record& record, const std::string& sd_root)
{
    std::vector<std::string> gone;
    klog::debug("homebrew", "uninstall: {} v{}, {} files", record.id, record.version, record.files.size());
    for (const auto& p : record.files)
        if (std::remove(join(sd_root, p).c_str()) == 0) gone.push_back(p);
        else klog::verbose("homebrew", "uninstall: {} not removed (errno {})", p, errno);
    // The folders left empty, deepest first, but never above the first level
    // below "/switch" or "/config" (rmdir fails on a folder that holds anything).
    std::set<std::string, std::greater<>> dirs;
    for (const auto& p : record.files) {
        std::string d = parent_of(p);
        while (std::count(d.begin(), d.end(), '/') >= 2) {
            dirs.insert(d);
            d = parent_of(d);
        }
    }
    for (const auto& d : dirs) ::rmdir(join(sd_root, d).c_str());
    klog::info("homebrew", "uninstall: {} of {} files removed, {} folders tried", gone.size(), record.files.size(), dirs.size());
    return gone;
}

}   // namespace homebrew
