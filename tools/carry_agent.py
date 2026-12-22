#!/usr/bin/env python3
# Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
"""The shared Boréale agent an .nro carries in its romfs: exefs.nsp and the
version.txt the kit's Components screen compares (boreale-kit's util/sysmodule).

The agent follows the submodule library/boreale-link and always goes by
boreale-link's own numbers (source=boreale-link), never by the app's:

- on a release (the submodule's commit is the tag vX.Y.Z of the version it
  names), it is that release's published file, checked against its manifest
  (channel=release): the same bytes whichever app installs it;
- on any other commit, main's between two releases, it is compiled from that
  commit and says so (channel=main, "main 2bef168" on screen): the version it
  names is the last release's, so the next release is newer.

A release of the app (CARRY_RELEASE_ONLY=1, set by the Makefile) takes the
first only. PlayGuard and PlayShelf have the same copy of this file.

Usage: tools/carry_agent.py <folder to write exefs.nsp and version.txt in>
"""
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LINK = os.path.join(ROOT, "library", "boreale-link")
REPO = "https://github.com/boreale-labs/boreale-link"
SOURCE = "boreale-link"
MAX_FILE = 4 * 1024 * 1024


def git(link, *args):
    return subprocess.run(["git", "-C", link, *args], check=True, capture_output=True, text=True).stdout.strip()


def version_of(link):
    """The last release's number, as release-please left it in the source."""
    with open(os.path.join(link, ".release-please-manifest.json"), encoding="utf-8") as f:
        version = json.load(f)["."]
    if not re.fullmatch(r"\d+\.\d+\.\d+", version):
        raise ValueError(f"boreale-link names no version: {version!r}")
    return version


def protocols_of(link):
    """The protocols of the headers the app is compiled with (bl:link, pg:agent)."""
    found = {}
    for key, name, path in (("relay", "BL_RELAY_PROTOCOL", "source/bl_relay.h"),
                            ("ipc", "AGENT_PROTOCOL", "modules/playguard/sync/agent_ipc.h")):
        with open(os.path.join(link, path), encoding="utf-8") as f:
            m = re.search(rf"^#define\s+{name}\s+(\d+)", f.read(), re.M)
        if not m:
            raise ValueError(f"{name} not found in boreale-link's {path}")
        found[key] = int(m.group(1))
    return found


def tag_commit(refs, version):
    """The commit of vX.Y.Z in `git ls-remote --tags`' lines (an annotated tag's: the ^{} line), "" without one."""
    found = dict(reversed(line.split("\t", 1)) for line in refs.splitlines() if "\t" in line)
    name = f"refs/tags/v{version}"
    return found.get(name + "^{}") or found.get(name, "")


def is_release(version, commit):
    """Whether `commit` is the release `version`; None when GitHub cannot say."""
    try:
        refs = subprocess.run(["git", "ls-remote", "--tags", REPO, f"v{version}", f"v{version}^{{}}"],
                              check=True, capture_output=True, text=True, timeout=60).stdout
    except (OSError, subprocess.SubprocessError):
        return None
    return tag_commit(refs, version) == commit


def fetch(url):
    with urllib.request.urlopen(url, timeout=60) as r:
        data = r.read(MAX_FILE + 1)
    if len(data) > MAX_FILE:
        raise ValueError(f"{url}: too large")
    return data


def check_release(manifest, nsp, version, protocols):
    """Refuses a file that is not the one the release's manifest describes, or that the app could not talk to."""
    m = json.loads(manifest)
    if m.get("name") != SOURCE or m.get("version") != version:
        raise ValueError(f"the manifest is not boreale-link {version}'s: {m.get('name')} {m.get('version')}")
    said = m.get("protocols", {})
    if {key: said.get(key) for key in protocols} != protocols:
        raise ValueError(f"the agent {version} speaks {said}, the app {protocols}")
    if hashlib.sha256(nsp).hexdigest() != m.get("sha256"):
        raise ValueError(f"the agent {version} is not the file its manifest describes")


def date_of(link):
    """The commit's date in UTC, 2026-12-22T09:00:31Z: what orders two agents of main that name the same version."""
    return subprocess.run(["git", "-C", link, "show", "-s", "--date=format-local:%Y-%m-%dT%H:%M:%SZ", "--format=%cd", "HEAD"],
                          check=True, capture_output=True, text=True, env={**os.environ, "TZ": "UTC"}).stdout.strip()


def version_txt(version, commit, nsp, channel, date):
    return (f"version={version}\ncommit={commit}\nsha256={hashlib.sha256(nsp).hexdigest()}\n"
            f"source={SOURCE}\nchannel={channel}\ndate={date}\n")


def compile_agent(link, version, commit):
    """Built as boreale-link's own CI builds one of main, with the kit beside it."""
    # A changed checkout is no commit of main.
    channel = "commit" if git(link, "status", "--porcelain", "--untracked-files=no") else "main"
    subprocess.run([os.environ.get("MAKE", "make"), "--no-print-directory", "-C", os.path.join(link, "agent"),
                    f"AGENT_VERSION={version}", f"AGENT_BUILD={version}-{channel}+{commit[:7]}",
                    f"AGENT_SOURCE={SOURCE}", f"AGENT_CHANNEL={channel}"], check=True)
    with open(os.path.join(link, "agent", "out", "boreale-link.nsp"), "rb") as f:
        return f.read(), channel


def main(dest):
    # What a build before left must not be taken for this one's.
    shutil.rmtree(dest, ignore_errors=True)
    version, commit = version_of(LINK), git(LINK, "rev-parse", "HEAD")
    released = is_release(version, commit)
    if released:
        base = f"{REPO}/releases/download/v{version}/"
        nsp = fetch(base + "boreale-link.nsp")
        check_release(fetch(base + "boreale-link.json"), nsp, version, protocols_of(LINK))
        channel = "release"
    elif os.environ.get("CARRY_RELEASE_ONLY") == "1":
        why = "GitHub could not be asked" if released is None else f"library/boreale-link is on {commit[:7]}, not on v{version}"
        sys.exit(f"carry_agent: a release of the app carries a release of the agent: {why}")
    else:
        nsp, channel = compile_agent(LINK, version, commit)
    os.makedirs(dest)
    with open(os.path.join(dest, "exefs.nsp"), "wb") as f:
        f.write(nsp)
    with open(os.path.join(dest, "version.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write(version_txt(version, commit, nsp, channel, date_of(LINK)))
    print(f"carry_agent: {version if channel == 'release' else channel + ' ' + commit[:7]} ({len(nsp)} bytes)")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
