// install_flow — Help & diagnostics › developer tools › Install from a URL:
// the address of a package on an HTTPS server (an NSP, NSZ, XCI or XCZ,
// served with ranges) asked with the keyboard, then the package installed
// to the SD card (install/installer.hpp) in the background: no dialog, the
// header's pill (with the downloads') shows how far it is, a toast ends it,
// and asking again while it runs offers to cancel it. One at a time, and not
// while a download installs (the queue waits for it). A content not signed by
// Nintendo stops it; the user may then install it anyway. Refused in read-only
// mode. The desktop build installs to its simulated console (sim/sim_install.cpp).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>

namespace install_flow
{

// Asks for an address, then installs it; while one installs, asks to cancel it.
void from_url();

// An install is under way.
bool busy();
// "Installing name · 34 %" for the header's pill, "" when none runs.
std::string summary();
// Asks, then cancels the install under way (what it wrote is undone).
void cancel_ask();

}   // namespace install_flow
