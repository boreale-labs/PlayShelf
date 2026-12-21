// See sd_fs.hpp.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/sd_fs.hpp"

#include <cstdio>
#include <fcntl.h>
#include <sys/statvfs.h>
#include <unistd.h>

#include "util/klog.hpp"
#include "util/paths.hpp"

namespace lantern_app
{

namespace
{
// 64 MiB to spare beyond the probe's 4 GiB: a refusal for want of room is not the file system's.
constexpr uint64_t SPARE = 64ull << 20;

SdFs s_known = SdFs::Unknown;
}   // namespace

SdFs probe_sd_fs(const std::string& sd_root, const SdProbe& probe)
{
    const std::string dir  = sd_root + "/config/playshelf";
    const std::string file = dir + "/fs-probe.tmp";
    probe.remove(file);   // a probe cut short by a crash or a power-off
    const uint64_t room = probe.free_bytes(dir);
    if (room < FAT32_FILE_LIMIT + SPARE) {
        klog::debug("sd_fs", "probe: {} byte(s) free, not enough to try", room);
        return SdFs::Unknown;
    }
    const bool grown = probe.grow(file, FAT32_FILE_LIMIT);
    probe.remove(file);
    klog::debug("sd_fs", "probe: a file of {} byte(s) {}", FAT32_FILE_LIMIT, grown ? "accepted" : "refused");
    return grown ? SdFs::Exfat : SdFs::Fat32;
}

SdProbe real_probe()
{
    SdProbe p;
    p.free_bytes = [](const std::string& dir) -> uint64_t {
        paths::ensure_dir(dir);
        struct statvfs fs;
        if (::statvfs(dir.c_str(), &fs) != 0) return 0;
        return (uint64_t)fs.f_bavail * (uint64_t)fs.f_frsize;
    };
    p.grow = [](const std::string& path, uint64_t size) -> bool {
        const int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
        if (fd < 0) return false;
        const bool ok = ::ftruncate(fd, (off_t)size) == 0;
        ::close(fd);
        return ok;
    };
    p.remove = [](const std::string& path) { std::remove(path.c_str()); };
    return p;
}

SdFs sd_fs()
{
    if (s_known == SdFs::Unknown) {
        s_known = probe_sd_fs(paths::sd_root(), real_probe());
        klog::info("sd_fs", "the SD card is {}", sd_fs_name(s_known));
    }
    return s_known;
}

SdFs sd_fs_known() { return s_known; }

bool nup_split_wanted(std::string_view mode, SdFs fs)
{
    if (mode == "always") return true;
    if (mode == "never") return false;
    return fs != SdFs::Exfat;
}

const char* sd_fs_name(SdFs fs)
{
    switch (fs) {
    case SdFs::Fat32: return "FAT32";
    case SdFs::Exfat: return "exFAT";
    default:          return "of an unknown file system";
    }
}

}   // namespace lantern_app
