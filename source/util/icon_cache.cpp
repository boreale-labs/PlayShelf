// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/icon_cache.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <system_error>
#include <vector>

#include "util/klog.hpp"

namespace icon_cache
{

bool reduce(const uint8_t* px, int w, int h, int max_w, int max_h, std::vector<uint8_t>& out, int& ow, int& oh)
{
    if (!px || w <= 0 || h <= 0 || max_w <= 0 || max_h <= 0) return false;
    const double scale = std::min({ 1.0, (double)max_w / w, (double)max_h / h });
    ow = std::max(1, (int)(w * scale));
    oh = std::max(1, (int)(h * scale));
    if (ow == w && oh == h) return false;
    out.assign((size_t)ow * (size_t)oh * 4, 0);
    for (int y = 0; y < oh; y++) {
        const int y0 = y * h / oh, y1 = std::max(y0 + 1, (y + 1) * h / oh);
        for (int x = 0; x < ow; x++) {
            const int x0 = x * w / ow, x1 = std::max(x0 + 1, (x + 1) * w / ow);
            uint32_t  sum[4] = { 0, 0, 0, 0 };
            for (int sy = y0; sy < y1; sy++)
                for (int sx = x0; sx < x1; sx++)
                    for (int k = 0; k < 4; k++) sum[k] += px[((size_t)sy * w + sx) * 4 + k];
            const uint32_t count = (uint32_t)((y1 - y0) * (x1 - x0));
            for (int k = 0; k < 4; k++) out[((size_t)y * ow + x) * 4 + k] = (uint8_t)(sum[k] / count);
        }
    }
    return true;
}

size_t prune_dir(const std::string& dir, size_t max_bytes)
{
    namespace fs = std::filesystem;
    const auto t0 = std::chrono::steady_clock::now();
    struct File
    {
        fs::path               path;
        fs::file_time_type     when;
        uintmax_t              size;
    };
    std::vector<File> files;
    uintmax_t         total = 0;
    std::error_code   ec;
    for (const auto& e : fs::directory_iterator(dir, ec)) {
        std::error_code fe;
        if (!e.is_regular_file(fe) || fe) continue;
        const uintmax_t size = e.file_size(fe);
        const auto      when = e.last_write_time(fe);
        if (fe) continue;
        files.push_back({ e.path(), when, size });
        total += size;
    }
    if (total <= max_bytes) {
        klog::debug("icons", "cache within limit: {} files, {} of {} bytes, {} ms", files.size(), (unsigned long long)total, max_bytes,
                    (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
        return 0;
    }
    std::sort(files.begin(), files.end(), [](const File& a, const File& b) { return a.when < b.when; });
    size_t gone = 0;
    for (const File& f : files) {
        if (total <= max_bytes) break;
        std::error_code re;
        if (fs::remove(f.path, re) && !re) {
            total -= f.size;
            gone++;
            klog::verbose("icons", "cache pruned: {} bytes freed", (unsigned long long)f.size);
        } else {
            klog::warn("icons", "cache: a file could not be removed ({})", re.message());
        }
    }
    klog::info("icons", "cache pruned: {} of {} files removed, {} bytes left (limit {}), {} ms", gone, files.size(),
               (unsigned long long)total, max_bytes, (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
    return gone;
}

}   // namespace icon_cache
