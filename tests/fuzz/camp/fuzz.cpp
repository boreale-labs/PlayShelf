// libFuzzer target: source/homebrew/camp on any bytes, as the request a phone
// sends. Beyond the sanitizers: nothing is read without the code, and what is
// read is a list of ids, each once.
#include <set>
#include <string>

#include "fuzz.h"
#include "homebrew/camp.hpp"
#include "homebrew/open_source.hpp"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    const std::string text((const char*)data, size), code = "k7Qm2xWd";
    (void)camp::may_become(text);
    (void)camp::private_address(text);
    if (camp::read(text, code, "switch")) {
        FUZZ_ASSERT(text.starts_with("GET /" + code) && camp::may_become(text));
        FUZZ_ASSERT(!camp::read(text, "k7Qm2xWe", "switch"));
    }
    if (const auto asked = camp::read("GET /" + code + "?switch=" + text + " HTTP/1.1\r\n\r\n", code, "switch")) {
        std::set<std::string> once;
        for (const std::string& id : asked->ids) FUZZ_ASSERT(open_source::is_id(id) && once.insert(id).second);
        FUZZ_ASSERT(camp::link_of(open_source::BIVOUAC, "fr", "switch", asked->ids).url.size() <= camp::LINK_MOST);
        FUZZ_ASSERT(camp::page("fr", text, text, asked->ids).find("<script") == std::string::npos);
    }
    return 0;
}
