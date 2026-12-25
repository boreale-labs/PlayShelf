// sim/sim_demo_text.cpp: the words the demo server says (its welcome, why it
// declined a request), in every language the app has.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <filesystem>
#include <string>

#include "check.h"
#include "sim/sim_demo_text.hpp"

int main()
{
    const std::string english_motd = sim_demo_text::motd("en-US"), english_reason = sim_demo_text::declined_reason("en-US");
    CHECK(!english_motd.empty() && !english_reason.empty());

    int languages = 0;
    for (const auto& entry : std::filesystem::directory_iterator("resources/i18n")) {
        const std::string lang = entry.path().filename().string();
        if (!entry.is_directory() || lang == "en-US") continue;
        languages++;
        const std::string motd = sim_demo_text::motd(lang), reason = sim_demo_text::declined_reason(lang);
        CHECK(!motd.empty() && motd != english_motd);
        CHECK(!reason.empty() && reason != english_reason);
        const std::string down = sim_demo_text::maintenance(lang);
        CHECK(!down.empty() && down != sim_demo_text::maintenance("en-US") && down.size() <= 512);
        CHECK(motd.size() <= 512 && reason.size() <= 512);   // what the SDK and Pulka read whole
    }
    CHECK(languages >= 14);

    CHECK(sim_demo_text::motd("es-419") == sim_demo_text::motd("es"));   // no words of its own
    CHECK(sim_demo_text::motd("fr-CA") == sim_demo_text::motd("fr"));
    CHECK(sim_demo_text::motd("") == english_motd);
    CHECK(sim_demo_text::motd("xx") == english_motd);
    return CHECK_DONE("sim_demo_text OK");
}
