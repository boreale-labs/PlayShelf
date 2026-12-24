#!/usr/bin/env python3
"""The README's screens (.github/readme/*.webp): the desktop smoke test's
"horizon" scenario, played once in each of GitHub's two themes, against the
demo's made-up games.

Needs `make desktop`, Xvfb, xdotool, ImageMagick and Pillow:
  xvfb-run -s "-screen 0 1280x720x24" python3 tools/readme_screenshots.py
"""
import os
import subprocess
import sys
import tempfile

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
README = os.path.join(ROOT, ".github", "readme")
# The README's name of each of the scenario's screens.
SCREENS = {"home": "01_home", "game": "04_game", "catalogue": "07_catalogue", "downloads": "09_downloads"}

for theme in ("dark", "light"):
    with tempfile.TemporaryDirectory() as out:
        subprocess.run([sys.executable, os.path.join(ROOT, "tools", "desktop_smoke.py"), out, "horizon"],
                       env=dict(os.environ, SMOKE_THEME=theme), check=True)
        for name, shot in SCREENS.items():
            Image.open(os.path.join(out, shot + ".png")).convert("RGB").save(
                os.path.join(README, f"{name}-{theme}.webp"), quality=84, method=6)
