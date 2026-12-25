// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/file_chunks.hpp"

#include <algorithm>
#include <map>
#include <utility>

#include "util/klog.hpp"

namespace lantern_app
{
namespace
{
bool usable(const lantern::ChunkIndex* index) { return index && index->chunker == lantern::Chunker::fixed; }

bool same_chunks(const lantern::ChunkIndex& a, const lantern::ChunkIndex& b)
{
    return std::ranges::equal(a.chunks, b.chunks, [](const lantern::IndexedChunk& x, const lantern::IndexedChunk& y) {
        return x.length == y.length && lantern::same_digest(x.sha256, y.sha256);
    });
}
}   // namespace

lantern::SourceMemory& mirror_memory(const std::string& uid)
{
    static std::mutex                                                    s_lock;
    static std::map<std::string, std::unique_ptr<lantern::SourceMemory>> s_memories;
    const std::lock_guard                                                hold(s_lock);
    auto&                                                                memory = s_memories[uid];
    if (!memory) memory = std::make_unique<lantern::SourceMemory>();
    return *memory;
}

SharedIndex::Found SharedIndex::find(lantern::Client& client, const std::string& uid, const lantern::DownloadTarget& target,
                                     const std::optional<library::ChunkList>& chunks)
{
    const std::lock_guard hold(lock);
    Found                 out{ nullptr, !doubted };
    const auto            digest = chunks && chunks->usable() ? lantern::digest_from_hex(chunks->sha256) : std::nullopt;
    if (!digest && !index) {
        klog::debug("download", "chunks: the server lists none for this file, read as it comes");
        return out;
    }
    auto file = std::make_unique<lantern::FileSources>(mirror_memory(uid), target);
    // The one had already is this server's too, or stands for it when it has none.
    const bool known = index && (!digest || chunks->sha256 == listed);
    if (known) {
        (void)file->use_index(*index);
        client.find_sources(*file, nullptr);
    }
    else {
        lantern::AppChunks ref;
        ref.url = chunks->url;
        ref.size = chunks->size;
        ref.sha256 = *digest;
        client.find_sources(*file, &ref);
        const lantern::ChunkIndex* its = usable(file->index()) ? file->index() : nullptr;
        if (its && index && its->chunker_size == index->chunker_size && !same_chunks(*its, *index)) {
            klog::warn("download", "chunks: this server lists other hashes for the same file, its bytes go with nobody else's");
            out.mixes = false;
        }
        else if (index) (void)file->use_index(*index);   // cut another way, or not to be had: the first one goes on
        else if (its && !doubted) {
            index = *its;
            listed = chunks->sha256;
        }
    }
    if (!usable(file->index())) {
        klog::info("download", "chunks: no list of them that is of use, read as it comes");
        return out;
    }
    klog::info("download", "chunks: {} of {} KiB at most{}, {} mirror(s)", file->index()->chunks.size(), file->index()->chunker_size >> 10,
               known ? ", by the list had already" : "", file->left());
    out.file = std::move(file);
    return out;
}

bool SharedIndex::wrong(const std::string& uid)
{
    const std::lock_guard hold(lock);
    failed.insert(uid);
    klog::debug("download", "chunks: {} server(s) do not match the list", failed.size());
    if (failed.size() < 2 || !index) return false;
    klog::warn("download", "chunks: two servers do not match the same list, it is not believed any more");
    index.reset();
    listed.clear();
    doubted = true;
    return true;
}

}   // namespace lantern_app
