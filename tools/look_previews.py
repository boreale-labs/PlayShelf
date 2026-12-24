#!/usr/bin/env python3
"""Takes the pictures of the looks shown by the screen that offers them (the
first start, and once on the settings of an earlier build):

    resources/img/looks/<look>[_plain]_<dark|light>.jpg

Each one is Home of the desktop build in that look, with the demo's made-up
games, reduced: Horizon in its own colours, Boréale in the Landscape palette
and in its own colours ("_plain"), as someone who updates has it. To run again
when one of these screens changes:

    make desktop
    xvfb-run -a -s "-screen 0 1280x720x24" python3 tools/look_previews.py [name ...]

Needs Xvfb, xdotool, ImageMagick and dbus, as tools/desktop_smoke.py.
"""
import json
import os
import signal
import subprocess
import sys
import tempfile
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APP = os.path.join(ROOT, "build-desktop", "pulka")
OUT = os.path.join(ROOT, "resources", "img", "looks")
LANDSCAPE = "@res/themes/landscape/theme.theme"
# name: (the look, its palette)
LOOKS = {
    "horizon": ("horizon", ""),
    "boreale": ("boreale", LANDSCAPE),
    "boreale_plain": ("boreale", ""),
}
SIZE = "720x405"     # two cards share the screen's width, half as much again on a TV
QUALITY = "84"


def take(name, theme):
    look, palette = LOOKS[name]
    run = tempfile.mkdtemp(prefix="look-preview-")
    data = os.path.join(run, "pulka_data")
    os.makedirs(data)
    config = {"schema": 1, "language": "en-US", "theme": theme, "theme_file": palette,
              "look_extra": {"schema": 1, "values": {"kit/appearance": look, "kit/festive": "off"}}}
    with open(os.path.join(data, "config.json"), "w", encoding="utf-8") as f:
        json.dump(config, f)
    env = dict(os.environ, LIBGL_ALWAYS_SOFTWARE="1", TZ="UTC", PULKA_SIM_NOW="1791475200", PULKA_SIM_VERSION="1.0.0:",
               PULKA_SIM_LATEST="offline", PULKA_SIM_NO_ATLAS="1", PULKA_SIM_SPEED="0", PULKA_SIM_STILL_FOCUS="1",
               PULKA_SIM_NO_FESTIVE="1")
    log_path = os.path.join(run, "app.log")
    with open(log_path, "w", encoding="utf-8") as log:
        proc = subprocess.Popen(["dbus-run-session", "--", "stdbuf", "-oL", "-eL", APP], cwd=run, env=env, stdout=log,
                                stderr=subprocess.STDOUT, start_new_session=True)
        try:
            end = time.time() + 40
            while "start-up: first screen ready" not in open(log_path, encoding="utf-8", errors="replace").read():
                if proc.poll() is not None or time.time() > end:
                    sys.exit(f"{name} {theme}: the app did not start (see {log_path})")
                time.sleep(0.3)
            time.sleep(3)
            if look == "boreale":
                subprocess.run(["xdotool", "key", "--delay", "60", "Right"], check=True)   # into Home: the sidebar folds
            time.sleep(4)   # the demo's pictures, then the toasts gone
            path = os.path.join(OUT, f"{name}_{theme}.jpg")
            subprocess.run(["import", "-window", "root", "-filter", "Lanczos", "-resize", SIZE, "-strip",
                            "-interlace", "none", "-sampling-factor", "4:2:0", "-quality", QUALITY, path], check=True)
        finally:
            os.killpg(proc.pid, signal.SIGTERM)
            proc.wait()
    print(f"{path}: {os.path.getsize(path) // 1024} KB")


def main():
    if len(sys.argv) > 1 and sys.argv[1] in ("-h", "--help"):
        sys.exit(__doc__)
    os.makedirs(OUT, exist_ok=True)
    for name in sys.argv[1:] or LOOKS:
        for theme in ("dark", "light"):
            take(name, theme)


if __name__ == "__main__":
    main()
