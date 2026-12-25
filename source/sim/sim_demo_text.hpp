// sim_demo_text — what the simulators' demo server says in its own words (its
// welcome, why it declined a request, why it is in maintenance), in the app's language: a real server
// writes these in its owner's. Not in resources/i18n: a console build has no
// demo server.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>
#include <string_view>

namespace sim_demo_text
{

// `lang` is the app's locale ("fr", "pt-BR"…); one without words of its own
// takes its language's ("es-419" → "es"), else English.
std::string motd(std::string_view lang);
std::string declined_reason(std::string_view lang);
std::string maintenance(std::string_view lang);

}   // namespace sim_demo_text
