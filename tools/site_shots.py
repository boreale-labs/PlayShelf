"""The app's screens the website shows (site/README.md): their names, the
parts of the console's 1280x720 screen they are cut to, the way to each in the
web simulator and the ones filmed in use. tools/site_screenshots.py
takes them, tools/build_site.py lays them out: one table, so that the size a
page announces is the picture's.

Each screen is a WebP per language, theme and cut:
<language>/<screen>-<light|dark>.webp and <language>/<screen>-phone-<light|dark>.webp;
a clip has its screen's name and cuts, in .mp4.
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
# The simulator's query that opens it on each screen, for whoever tries it
# (web/README.md, `rec=`). The waits are for the demo server's answer, then for
# each screen to come; a slow network, so that a download is still there.
_QUEUED = "tab=catalogue&speed=5&rec=w40.right.down.w5.a.w20.a.w20.right.a.w20.a.w20.left*2.down.right"
LIVE = {
    "home": "rec=w20.right.down*3",
    "catalogue": "tab=catalogue&rec=w20.right",
    "game_sheet": "tab=catalogue&rec=w40.right.down.w5.a",
    "downloads": _QUEUED,
    "paused": f"{_QUEUED}.w10.x",
    "saves": "tab=catalogue&rec=w40.right.a.w15.down*12.up*3.a.w20.down*2.a",
    "library": "tab=library&rec=w20.right",
    "sign_in": "tab=catalogue&sign_in=pending&rec=w50.right.a",
}
# The screens filmed too (site/assets/clips/), from the moment of their
# picture: how many seconds are recorded, what is pressed when, from when and
# how many times faster the clip plays them, and how long it stays on the last
# picture.
CLIPS = {
    # The downloads taken up again where they were, until the next one starts:
    # the wait on their slow network shortened.
    "paused": {"seconds": 16, "steps": [(1.2, "x")], "faster": (2, 3)},
    # The sign-in approved on the phone, and the console connected.
    "sign_in": {"seconds": 5, "steps": [], "hold": 1.5},
}


def size(screen, phone=False):
    """The width and height of a screen's picture."""
    return SCREENS[screen][1 if phone else 0][2:]


def played(screen, frames):
    """The clip's frames, [(when, picture)], at the pace it plays them."""
    clip = CLIPS[screen]
    start, times = clip.get("faster", (0, 1))
    frames = [(when if when < start else start + (when - start) / times, picture) for when, picture in frames]
    return frames + [(frames[-1][0] + clip["hold"], frames[-1][1])] if "hold" in clip else frames


def file(screen, theme, phone=False, clip=False):
    """A picture's name, or its clip's, in its language's folder."""
    return f"{screen}{'-phone' if phone else ''}-{theme}.{'mp4' if clip else 'webp'}"
