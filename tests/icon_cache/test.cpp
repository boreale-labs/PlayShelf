// util/icon_cache: the LRU of decoded pictures (entry and byte bounds, the
// least recently used goes first, a read renews, a value too heavy is not
// kept), reduce() (bounds, proportions, mean of the covered pixels, nothing
// to do) and the size bound of the icon folder (the oldest files go first,
// nothing under the bound, a missing folder).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "check.h"
#include "util/icon_cache.hpp"

namespace
{
namespace fs = std::filesystem;
using Lru = icon_cache::Lru<int>;

std::shared_ptr<const int> v(int n) { return std::make_shared<const int>(n); }

void test_entries()
{
    Lru lru(2, 1000);
    lru.put("a", v(1), 10);
    lru.put("b", v(2), 10);
    CHECK(lru.get("a") && *lru.get("a") == 1);   // a renewed: b is the oldest
    lru.put("c", v(3), 10);
    CHECK(lru.size() == 2);
    CHECK(!lru.get("b"));
    CHECK(lru.get("a") && lru.get("c"));
}

void test_bytes()
{
    Lru lru(10, 100);
    lru.put("a", v(1), 60);
    lru.put("b", v(2), 30);
    CHECK(lru.bytes() == 90);
    lru.put("c", v(3), 30);   // 120 > 100: a, the oldest, goes
    CHECK(!lru.get("a") && lru.get("b") && lru.get("c"));
    CHECK(lru.bytes() == 60);
    lru.put("huge", v(4), 101);   // heavier than the whole budget: not kept
    CHECK(!lru.get("huge") && lru.bytes() == 60);
    lru.put("b", v(5), 10);   // replaced, its weight too
    CHECK(*lru.get("b") == 5 && lru.bytes() == 40 && lru.size() == 2);
    lru.put("none", nullptr, 1);
    CHECK(lru.size() == 2);
    lru.clear();
    CHECK(lru.size() == 0 && lru.bytes() == 0 && !lru.get("b"));
}

void put_file(const fs::path& p, size_t size, int age_seconds)
{
    std::ofstream(p, std::ios::binary) << std::string(size, 'x');
    fs::last_write_time(p, fs::file_time_type::clock::now() - std::chrono::seconds(age_seconds));
}

void test_prune()
{
    const fs::path dir = fs::temp_directory_path() / "playshelf_icon_cache";
    fs::remove_all(dir);
    fs::create_directories(dir / "sub");
    CHECK(icon_cache::prune_dir((dir / "missing").string(), 0) == 0);
    put_file(dir / "old", 40, 300);
    put_file(dir / "mid", 40, 200);
    put_file(dir / "new", 40, 100);
    put_file(dir / "sub" / "kept", 500, 1000);   // a sub-folder is left alone
    CHECK(icon_cache::prune_dir(dir.string(), 120) == 0);   // exactly at the bound
    CHECK(fs::exists(dir / "old"));
    CHECK(icon_cache::prune_dir(dir.string(), 100) == 1);   // the oldest goes
    CHECK(!fs::exists(dir / "old") && fs::exists(dir / "mid") && fs::exists(dir / "new"));
    CHECK(icon_cache::prune_dir(dir.string(), 40) == 1);
    CHECK(!fs::exists(dir / "mid") && fs::exists(dir / "new") && fs::exists(dir / "sub" / "kept"));
    fs::remove_all(dir);
}
void test_reduce()
{
    std::vector<uint8_t> out;
    int                  ow = 0, oh = 0;
    // 4 × 2 → at most 2 × 2: halved (2 × 1), each pixel the mean of two.
    const uint8_t src[4 * 2 * 4] = { 0,  0,  0,  255, 100, 100, 100, 255, 200, 0,   0,   255, 200, 200, 0,   255,
                                     40, 40, 40, 255, 60,  60,  60,  255, 0,   100, 0,   255, 0,   0,   200, 255 };
    CHECK(icon_cache::reduce(src, 4, 2, 2, 2, out, ow, oh));
    CHECK(ow == 2 && oh == 1 && out.size() == 2 * 1 * 4);
    CHECK(out[0] == 50 && out[1] == 50 && out[2] == 50 && out[3] == 255);   // (0+100+40+60)/4
    CHECK(out[4] == 100 && out[5] == 75 && out[6] == 50);                   // (200+200+0+0)/4 ...
    // Proportions kept, the bounds a limit and not a target.
    std::vector<uint8_t> big(400 * 100 * 4, 7);
    CHECK(icon_cache::reduce(big.data(), 400, 100, 100, 100, out, ow, oh));
    CHECK(ow == 100 && oh == 25);
    // Nothing to do: it fits, no bound, no pixels.
    out.assign(3, 9);
    CHECK(!icon_cache::reduce(big.data(), 400, 100, 400, 100, out, ow, oh));
    CHECK(!icon_cache::reduce(big.data(), 400, 100, 0, 0, out, ow, oh));
    CHECK(!icon_cache::reduce(nullptr, 400, 100, 10, 10, out, ow, oh));
    CHECK(out.size() == 3);   // untouched
    // Never empty: a very thin picture keeps one pixel a side.
    std::vector<uint8_t> thin(1000 * 2 * 4, 1);
    CHECK(icon_cache::reduce(thin.data(), 1000, 2, 10, 10, out, ow, oh));
    CHECK(ow == 10 && oh == 1);
}
}   // namespace

int main()
{
    test_entries();
    test_bytes();
    test_prune();
    test_reduce();
    CHECK_DONE("icon_cache");
}
