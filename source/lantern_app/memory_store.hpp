// Credentials held in memory: those of a sign-in until they are kept, or of an
// access already replaced, for the time it takes to have it withdrawn.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <optional>

#include <lantern/credentials.hpp>

namespace lantern_app
{

struct MemoryStore final : lantern::CredentialStore
{
    std::optional<lantern::Credentials> held;

    lantern::Result<std::optional<lantern::Credentials>> load(std::string_view, lantern::Allocator) override { return held; }
    lantern::Result<void> store(std::string_view, const lantern::Credentials& c) override
    {
        held = c;
        return {};
    }
    lantern::Result<void> erase(std::string_view) override
    {
        held.reset();
        return {};
    }
};

}   // namespace lantern_app
