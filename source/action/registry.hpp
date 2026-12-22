// registry — PlayShelf in the Boréale homebrews' registry
// (sd:/config/boreale/apps/playshelf.conf, action/shared_bell_logic): its
// version, where its .nro is, and whether its state goes out through the
// agent (`publish=1` or `publish=0`: Preferences › Publish PlayShelf's
// state). Its bell, next to it, is the kit's (action/notices).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

namespace registry
{

// Written off the UI thread, only when it changed: once per start, when the
// main screen is there, and after that preference changed. UI thread.
void write();

}   // namespace registry
