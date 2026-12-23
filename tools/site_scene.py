"""The place Pulka's website opens on (tools/build_site.py): someone on skis,
at the edge of the lake, pulling a pulka loaded with games. SVG in the
coordinates and the classes of boreale-site's landscape (boreale_site/
landscape.py, docs/design.md), which mirrors it in the water.
"""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "library", "boreale-site"))
from boreale_site import landscape  # noqa: E402


def limb(*joints):
    """An arm or a leg: through `joints` (x, y, radius), each part tapering
    from one to the next."""
    out = []
    for (x1, y1, r1), (x2, y2, r2) in zip(joints, joints[1:]):
        length = math.hypot(x2 - x1, y2 - y1)
        # The two circles' outer tangents: their angle to the line between the centres.
        along, off = math.atan2(y2 - y1, x2 - x1), math.acos((r1 - r2) / length)
        points = [(x + r * math.cos(along + side * off), y + r * math.sin(along + side * off))
                  for x, y, r, side in ((x1, y1, r1, 1), (x2, y2, r2, 1), (x2, y2, r2, -1), (x1, y1, r1, -1))]
        (ax, ay), (bx, by), (cx, cy), (dx, dy) = points
        out.append(f"M{ax:.1f} {ay:.1f}L{bx:.1f} {by:.1f}A{r2} {r2} 0 0 0 {cx:.1f} {cy:.1f}L{dx:.1f} {dy:.1f}A{r1} {r1} 0 1 0 {ax:.1f} {ay:.1f}Z")
    return f'<path class="s-build" d="{"".join(out)}"/>'


def case(x, height, width, lean, cover):
    """A game's case standing in the sled, its foot at `x`: lit as a window
    is, `cover` drawn dark on it, its middle at 0 0."""
    top = 452 - height
    return (f'<g transform="rotate({lean} {x} 452)"><rect class="s-window" x="{x - width / 2}" y="{top}" width="{width}" height="{height + 6}" rx="5"/>'
            f'<g class="s-build" transform="translate({x} {top + height / 2})">{cover}</g></g>')


PLAY = '<path d="M-9-11Q-9-15-5.500-13L11-3Q14-1 11 1L-5.5 11Q-9 13-9 9Z"/>'
HILLS = '<path d="M-17 24V8L-7-6 1 5 7-2 17 10V24Z"/><circle cx="7" cy="-16" r="5"/>'
SPINE = '<path d="M-3-17h6v24h-6z"/>'

SLED = (
    landscape.glow(610, 424, 128)
    + case(566, 58, 40, -5, HILLS) + case(598, 50, 15, -2, SPINE) + case(630, 66, 44, 3, PLAY) + case(665, 46, 15, 9, SPINE)
    # The tub, low and long, its bow raised; then the runner under it.
    + '<path class="s-build" d="M524 444Q600 454 690 442 716 438 730 418 736 414 738 420 734 456 704 470 690 476 670 476H556Q534 476 527 458 522 446 524 444Z"/>'
      '<path class="s-line" stroke-width="4" d="M520 483H684C716 483 740 462 744 424"/>'
      '<path class="s-line" stroke-width="3" d="M560 476V483M620 476V483M676 476V483"/>'
)

# The shafts, from the bow to the belt.
SHAFTS = '<path class="s-line" opacity=".7" stroke-width="2.5" d="M739 434C776 436 806 428 846 416"/>'

SKIER = (
    # The body leans into it a little with each push (site.css, .p-body); the skis stay on the snow.
    # The skis, the back one still pushing.
    '<path class="s-line" stroke-width="3.5" d="M764 477L858 484M832 484H944Q956 484 963 475"/>'
    '<g class="p-body">'
    # The poles, the far one planted, the near one trailing.
    '<path class="s-line" opacity=".7" stroke-width="2.5" d="M921 380L902 484M815 402L770 474"/>'
    # Behind: the leg that pushes, its heel up, and the arm.
    + limb((848, 418, 9), (836, 446, 7), (806, 464, 4.5)) + limb((806, 466, 4.5), (818, 478, 3.5))
    + limb((868, 370, 7), (844, 390, 5.5), (817, 398, 4)) + limb((817, 399, 4.5), (813, 404, 4))
    # The leg in front, on its ski.
    + limb((850, 418, 10), (884, 440, 7.5), (873, 474, 4.8)) + limb((873, 477, 5), (889, 479, 3.8))
    # The jacket, leaning into it.
    + '<path class="s-build" d="M836 424C835 400 844 374 860 362 868 356 882 358 886 368 888 380 878 404 868 426 862 434 838 434 836 424Z"/>'
    # The scarf, behind in the wind.
      '<path class="s-build p-scarf" d="M880 360C864 352 852 360 840 354 834 351 830 346 824 348 829 356 838 362 848 364 860 366 870 368 880 368Z"/>'
    + limb((874, 370, 7), (898, 392, 5.5), (919, 380, 4)) + limb((919, 380, 4.8), (923, 376, 4))
    # The head, in its hat.
    + limb((878, 366, 6), (887, 352, 6)) + '<circle class="s-build" cx="890" cy="349" r="9.5"/>'
      '<path class="s-build" d="M879 347C878 334 888 327 896 331 903 334 904 342 902 347Z"/><circle class="s-build" cx="886" cy="328" r="4.2"/></g>'
)


def pines(*trees):
    return "".join(landscape.pine(x, height) for x, height in trees)


# The wood goes by (site.css, .p-wood): twice the same, 2000 long.
WOOD = pines((-268, 62), (-236, 108), (-204, 82), (302, 76), (336, 124), (372, 92), (404, 54), (1034, 60), (1070, 104), (1106, 138), (1142, 84), (1556, 118), (1590, 74))
FOREST = f'<g class="p-wood"><g id="wood">{WOOD}</g><use href="#wood" x="2000"/></g>'
PLACE = FOREST + SLED + SHAFTS + SKIER
GROUND = landscape.shore(-1400, 2840)
