"""The app's screens the website shows (site/README.md): their names and the
parts of the console's 1280x720 screen they are cut to. tools/site_screenshots.py
takes them, tools/build_site.py lays them out: one table, so that the size a
page announces is the picture's.

Each screen is a WebP per language, theme and cut:
<language>/<screen>-<light|dark>.webp and <language>/<screen>-phone-<light|dark>.webp.
"""
THEMES = ("light", "dark")
WHOLE = (0, 0, 1280, 720)
# A screen: (its part shown, the part a phone shows, where the whole would be
# too small to read), each (x, y, width, height).
SCREENS = {
    "home": (WHOLE, (100, 380, 460, 272)),
    "catalogue": (WHOLE, (150, 205, 505, 441)),
    "game_sheet": (WHOLE, (60, 96, 632, 552)),
    "downloads": (WHOLE, (108, 92, 632, 552)),
    "paused": (WHOLE, (110, 224, 560, 230)),
    "saves": (WHOLE, (214, 408, 600, 236)),
    "library": (WHOLE, (96, 84, 632, 552)),
    "preferences": (WHOLE, (96, 84, 632, 552)),
    "sign_in": ((52, 86, 1176, 432), (64, 172, 740, 336)),
}


def size(screen, phone=False):
    """The width and height of a screen's picture."""
    return SCREENS[screen][1 if phone else 0][2:]


def file(screen, theme, phone=False):
    """A picture's name, in its language's folder."""
    return f"{screen}{'-phone' if phone else ''}-{theme}.webp"
