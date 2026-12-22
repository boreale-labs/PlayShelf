// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/no_prices.hpp"

#include <filesystem>
#include <system_error>

#include <aurore/extern/nlohmann/json.hpp>

#include "util/klog.hpp"
#include "util/paths.hpp"

namespace no_prices
{

size_t clean(const std::string& config_file, int config_schema, const std::string& cache_dir)
{
    size_t gone = 0;
    klog::info("config", "prices: removing cached prices, the country setting and price notices");

    // The cached prices of each country.
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(cache_dir, ec)) {
        const std::string name = e.path().filename().string();
        if (name.starts_with("prices_") && name.ends_with(".json") && std::filesystem::remove(e.path(), ec)) {
            gone++;
            klog::verbose("config", "prices: cache file {} removed", name);
        }
    }
    klog::debug("config", "prices: {} cache files removed", gone);

    // config.json's prices_country, its other keys as they are.
    std::string text;
    if (paths::read_file(config_file, text)) {
        nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
        const auto     schema = j.is_object() ? j.find("schema") : j.end();
        const bool     newer = schema != j.end() && schema->is_number_unsigned() && schema->get<uint64_t>() > (uint64_t)config_schema;
        if (j.is_object() && !newer && j.erase("prices_country") &&
            paths::atomic_write(config_file, j.dump(2, ' ', false, nlohmann::json::error_handler_t::replace) + "\n")) {
            gone++;
            klog::debug("config", "prices: prices_country removed from the config");
        } else if (newer) {
            klog::warn("config", "prices: config is from a newer schema, left as it is");
        }
    }

    klog::info("config", "prices: {} items removed", gone);
    return gone;
}

}   // namespace no_prices
