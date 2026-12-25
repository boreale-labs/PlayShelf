// libFuzzer target: source/homebrew/open_source on any bytes, read as each of
// the documents a source publishes, then as an address typed. Beyond the
// sanitizers: an address is https or none, what installs has a fingerprint of
// 64 hex digits, a line of a list its id, and no name of an archive goes where
// nothing may be written.
#include <string>

#include "fuzz.h"
#include "homebrew/open_source.hpp"

namespace
{
bool secure(const std::string& url)
{
    return url.empty() || url.starts_with("https://");
}

bool fingerprint(const std::string& hex)
{
    return hex.size() == 64 && hex.find_first_not_of("0123456789abcdef") == std::string::npos;
}
}   // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    using namespace open_source;
    const std::string text((const char*)data, size);
    std::string       why;
    if (const auto source = read_source(text, &why)) {
        for (const List& list : source->lists) FUZZ_ASSERT(secure(address(BIVOUAC, list.file)));
        FUZZ_ASSERT(secure(source->moved));
        FUZZ_ASSERT(secure(address(BIVOUAC, sheet_path(*source, "an-id"))));
        FUZZ_ASSERT(secure(picture(*source, BIVOUAC, text.substr(0, 40))));
        (void)language_for(*source, "fr-CA");
    }
    if (auto rows = read_list(text, "switch", &why)) {
        FUZZ_ASSERT(rows->size() <= MAX_ROWS);
        translate(*rows, read_texts(text));
        for (size_t i = 0; i < rows->size() && i < 8; ++i) {
            FUZZ_ASSERT(!(*rows)[i].id.empty());
            for (const size_t other : alike(*rows, (*rows)[i].id, 6)) FUZZ_ASSERT(other < rows->size());
            for (const size_t other : of_author(*rows, (*rows)[i].id)) FUZZ_ASSERT(other < rows->size());
        }
    }
    if (auto sheet = read_sheet(text, "card-keeper", &why)) {
        translate(*sheet, read_texts(text));
        (void)sheet->gravest();
        for (const File& file : sheet->files) {
            FUZZ_ASSERT(secure(file.url) && secure(file.page));
            if (!file.installs()) continue;
            FUZZ_ASSERT(fingerprint(file.sha256) && file.size > 0);
            for (const auto& [name, to] : places(file.install, { "switch/a.nro", "../a.nro", "atmosphere/package3", "a/b.txt", text.substr(0, 60) }, &why))
                FUZZ_ASSERT(may_place(to));
        }
    }
    FUZZ_ASSERT(secure(typed_address(text)));
    FUZZ_ASSERT(!may_place("/" + text + "/../x"));
    (void)host_of(text);
    (void)older(text.substr(0, size / 2), text.substr(size / 2));
    return 0;
}
