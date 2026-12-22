#!/usr/bin/env python3
"""The website's screenshots (site/README.md): the screens of its gallery
and documentation, taken from the web simulator in headless Chromium in each
language of the site, in the dark theme the site shows, as
<out-dir>/<language>/<screen>-dark.webp (1280x720, the canvas).
tools/build_site.py uses them when SITE_SCREENSHOTS names <out-dir>; without
them, the site has the English ones of images/screenshots/, which this
script also makes (--png: the English screens in the light theme too, as
<out-dir>/en-US/<screen>.webp and images/screenshots/<screen>.png).

The console is the smoke test's (tools/web_smoke.py): the same moment (the
footer's clock too), the focus still, the demo library server, no Christmas
decor whatever the day; a game of it installed on the way, so the Library and
the Downloads show it. The badge says the last release's version
(.release-please-manifest.json; 1.0.0 before the first one).

A tab is taken with the focus in its page: on the sidebar, it is open and
covers the page's left side. Which tab it is, and the sidebar closed, are read
in the picture (rail()): a press missed or one too many is a start taken
again, never a screen under its neighbour's name.

Usage: tools/site_screenshots.py <simulator-dir> <out-dir> [language…] [--png]
(the site's languages, site/i18n/*.json, by default; needs Playwright for
Python with Chromium; PLAYWRIGHT_CHROMIUM=<path> for a browser of its own, see chromium_path.py).
The languages are taken SITE_SCREENSHOT_JOBS at a time (the processors, by
default), each in a process and a browser of its own.
"""
import base64
import concurrent.futures
import functools
import glob
import http.server
import json
import multiprocessing
import os
import sys
import threading
import time

import chromium_path
from playwright.sync_api import sync_playwright

# The gallery's screens, in the order they are taken: each from the one before.
SCREENS = ["catalogue", "game_sheet", "downloads", "library", "preferences"]
NOW = 1791471600   # tools/web_smoke.py's
FIXED = f"now={NOW}&still_focus=1&no_festive=1&tab=catalogue&speed=0"
START_S = 120
TRIES = 3
# The sidebar's icons, closed: the middle of each tab's on the canvas.
RAIL = {"home": 116, "library": 172, "catalogue": 228, "downloads": 284, "preferences": 352, "about": 408}


class Wrong(Exception):
    """A screen that is not the one asked for."""


class Handler(http.server.SimpleHTTPRequestHandler):
    def end_headers(self):
        self.send_header("Cross-Origin-Opener-Policy", "same-origin")
        self.send_header("Cross-Origin-Embedder-Policy", "require-corp")
        self.send_header("Cache-Control", "no-cache")
        super().end_headers()

    def log_message(self, *args):
        pass


def settle(page, seconds=1.5):
    """A moment for the screen to settle (Aurore's animations, a toast), and
    as long again as Aurore still holds the input, up to 5 s."""
    time.sleep(seconds)
    end = time.time() + 5
    while time.time() < end and page.evaluate("Module.ccall('playshelf_web_busy', 'number', [], [])"):
        time.sleep(0.1)
    page.evaluate("new Promise((done) => requestAnimationFrame(() => requestAnimationFrame(done)))")


def logged(page, text, seconds):
    end = time.time() + seconds
    while time.time() < end:
        if page.evaluate("(t) => logLines.some(([line]) => line.includes(t))", text):
            return True
        time.sleep(0.25)
    return False


def version():
    """The last release's, for the header's badge."""
    with open(".release-please-manifest.json", encoding="utf-8") as f:
        last = json.load(f)["."]
    return "1.0.0" if last == "0.0.0" else last


def rail(page):
    """The tab whose icon the closed sidebar highlights; None when it is open
    or there is none. Beside each icon, the highlight's colour or the
    sidebar's; to the right of the closed sidebar, neither a highlight."""
    points = page.evaluate("""(rows) => {
        const c = document.createElement('canvas');
        c.width = 1280;
        c.height = 720;
        const g = c.getContext('2d');
        g.drawImage(canvas, 0, 0, 1280, 720);
        const at = (x, y) => Array.from(g.getImageData(x, y, 1, 1).data.slice(0, 3));
        return rows.map((y) => [at(30, y + 18), at(90, y + 18)]);
    }""", list(RAIL.values()))

    def apart(a, b):
        return sum(abs(x - y) for x, y in zip(a, b))
    plain = [sorted(p[0][i] for p in points)[len(points) // 2] for i in range(3)]
    marked = [(name, p) for name, p in zip(RAIL, points) if apart(p[0], plain) > 15]
    if len(marked) != 1 or apart(*marked[0][1]) <= 15:
        return None
    return marked[0][0]


def take(browser, base, lang, theme, out):
    """The screens in `lang` and `theme`, all of them or an exception."""
    context = browser.new_context(viewport={"width": 1600, "height": 1000}, locale=lang, timezone_id="UTC",
                                  bypass_csp=True)
    page = context.new_page()
    try:
        # The footer's clock follows the browser's.
        page.clock.install(time=NOW)
        page.clock.resume()
        page.goto(f"{base}?{FIXED}&version={version()}:&lang={lang}&theme={theme}")
        page.wait_for_function("document.body && document.body.dataset.playshelf === 'ready'", timeout=START_S * 1000)
        shots = {}

        def shot(name, seconds=1.5):
            settle(page, seconds)
            if name in RAIL and rail(page) != name:
                raise Wrong(f"{name}: the sidebar is open, or on another tab ({rail(page)})")
            data = page.evaluate("canvas.toDataURL('image/webp', 0.9)")
            shots[name] = base64.b64decode(data.split(",", 1)[1])

        time.sleep(2)   # the catalogue and its icons, from the demo server
        page.evaluate("(s) => runSteps(s)", "right")
        shot("catalogue")
        page.evaluate("(s) => runSteps(s)", "down.a")
        shot("game_sheet")
        page.evaluate("(s) => runSteps(s)", "a")
        # The sheet was the game's, then. Its packages are named in the page's
        # language: their version alone is waited for.
        if not logged(page, "v65536 installed", 60):
            raise Wrong("game_sheet: the demo game was not installed")
        # Its toast gone (3 s), then each tab from the sidebar, and into its page.
        page.evaluate("(s) => runSteps(s)", "b.left.down.right")
        shot("downloads", 5)
        page.evaluate("(s) => runSteps(s)", "left.up*2.right")
        shot("library")
        page.evaluate("(s) => runSteps(s)", "left.down*3.right")
        shot("preferences")
        suffix = "-dark" if theme == "dark" else ""
        os.makedirs(os.path.join(out, lang), exist_ok=True)
        for name, data in shots.items():
            with open(os.path.join(out, lang, f"{name}{suffix}.webp"), "wb") as f:
                f.write(data)
        print(f"site screenshots: {lang} {theme}: {len(shots)} screens", flush=True)
    finally:
        context.close()


def run(base, lang, theme, out):
    """One language in one theme, in a Playwright and a browser of its own (a
    worker process): SwiftShader's GPU process can stop answering after a
    few starts in one browser. True when every screen was taken; a start that
    fails (a timeout, a browser gone, a wrong screen) is taken again."""
    for attempt in range(1, TRIES + 1):
        try:
            with sync_playwright() as p:
                browser = p.chromium.launch(
                    executable_path=chromium_path.executable(p),
                    args=["--use-angle=swiftshader", "--enable-unsafe-swiftshader", "--ignore-gpu-blocklist"])
                try:
                    take(browser, base, lang, theme, out)
                    return True
                finally:
                    browser.close()
        except Exception as e:
            print(f"site screenshots: {lang} {theme}: {str(e).splitlines()[0]} (try {attempt} of {TRIES})", flush=True)
    return False


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if len(args) < 2:
        print(__doc__)
        return 2
    site, out = args[0], args[1]
    langs = args[2:] or sorted(os.path.basename(p)[:-5] for p in glob.glob("site/i18n/*.json"))
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Handler, directory=site))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    base = f"http://127.0.0.1:{server.server_address[1]}/"
    # The light theme only for the English PNGs.
    runs = [(lang, theme) for lang in langs
            for theme in (("dark", "light") if lang == "en-US" and "--png" in sys.argv else ("dark",))]
    jobs = max(1, int(os.environ.get("SITE_SCREENSHOT_JOBS") or os.cpu_count() or 1))
    # Spawned, not forked: a fork of this process would copy the server's thread.
    with concurrent.futures.ProcessPoolExecutor(min(jobs, len(runs)), mp_context=multiprocessing.get_context("spawn")) as pool:
        done = list(pool.map(run, *zip(*[(base, lang, theme, out) for lang, theme in runs])))
    failed = done.count(False)
    if "--png" in sys.argv and os.path.exists(os.path.join(out, "en-US", f"{SCREENS[0]}.webp")):
        from PIL import Image
        for name in SCREENS:
            Image.open(os.path.join(out, "en-US", f"{name}.webp")).save(
                os.path.join("images", "screenshots", f"{name}.png"), optimize=True)
        print("site screenshots: images/screenshots/*.png written")
    server.shutdown()
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
