// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/notices_read.hpp"

#include <algorithm>
#include <filesystem>
#include <string_view>
#include <system_error>
#include <vector>

#include <aurore/extern/nlohmann/json.hpp>

#include "util/klog.hpp"
#include "util/paths.hpp"
#include "util/text_schema.hpp"

namespace notices_read
{

namespace
{
constexpr int SCHEMA = 1;   // the last one `file` had

// "id:0123abcd", the id of lower-case letters, digits, '_', '.' and ':'.
bool is_key(std::string_view line)
{
    const size_t colon = line.rfind(':');
    if (colon == std::string_view::npos || colon == 0 || line.size() - colon != 9 || line.size() > 80) return false;
    return line.substr(0, colon).find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_.:") == std::string_view::npos &&
           line.substr(colon + 1).find_first_not_of("0123456789abcdef") == std::string_view::npos;
}

std::vector<std::string> keys_of(std::string_view text)
{
    std::vector<std::string> out;
    while (!text.empty()) {
        const size_t     end = text.find('\n');
        std::string_view line = text.substr(0, end);
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
        if (line.ends_with('\r')) line.remove_suffix(1);
        if (!is_key(line) || line.starts_with("sale.") || line.starts_with("lowest.")) continue;
        if (line.starts_with("kit.")) line.remove_prefix(4);
        out.emplace_back(line);
    }
    return out;
}
}   // namespace

size_t carry(const std::string& file, const std::string& config_file, int config_schema)
{
    std::string text;
    if (!paths::read_file(file, text)) {
        klog::verbose("config", "no {}: nothing read to carry over", file);
        return 0;
    }
    if (text_schema::of(text) > SCHEMA) {
        klog::warn("config", "{} is from a newer build, left as it is", file);
        return 0;
    }
    const std::vector<std::string> keys = keys_of(text);

    size_t carried = 0;
    if (!keys.empty()) {
        // No config.json: one with these keys alone, the others at their
        // defaults. One that does not parse is put aside by config::load():
        // its keys are lost with every other setting.
        std::string    before;
        const bool     there = paths::read_file(config_file, before);
        nlohmann::json j = there ? nlohmann::json::parse(before, nullptr, false) : nlohmann::json::object();
        if (j.is_object()) {
            const auto schema = j.find("schema");
            if (schema != j.end() && schema->is_number_unsigned() && schema->get<uint64_t>() > (uint64_t)config_schema) {
                klog::warn("config", "config is from a newer schema: {} left as it is", file);
                return 0;
            }
            if (!there) j["schema"] = config_schema;
            auto& read = j["notices_read"];
            if (!read.is_array()) read = nlohmann::json::array();
            for (const std::string& key : keys) {
                if (std::ranges::find(read, nlohmann::json(key)) != read.end()) continue;
                read.push_back(key);
                carried++;
            }
            std::string why;
            if (carried && !paths::atomic_write(config_file, j.dump(2, ' ', false, nlohmann::json::error_handler_t::replace) + "\n", &why)) {
                klog::error("config", "read notices not carried over, {} kept: {}", file, why);
                return 0;
            }
        } else {
            klog::warn("config", "config not readable: the read notices go with it");
        }
    }
    std::error_code ec;
    std::filesystem::remove(file, ec);
    if (ec) klog::warn("config", "{} not removed: {}", file, ec.message());
    klog::info("config", "{} read notice(s) of {} carried over to the settings", carried, keys.size());
    return carried;
}

}   // namespace notices_read
