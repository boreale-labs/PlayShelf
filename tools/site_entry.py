"""This site's entry in the list of Boréale's sites, for build_site.py and
check_site_links.py. boreale-site's sites.json still has it as PlayShelf, the
app's earlier name: until it lists Pulka, its entry is read here under the
new name, and its mark is this repository's. Its key stays boreale-site's
own (the texts and the mark are found by it).

To drop once library/boreale-site has a "pulka" entry: the scripts then take
boreale.Site("pulka") and boreale-site's mark, as the other sites do."""
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "library" / "boreale-site"))
import boreale_site as boreale  # noqa: E402

KEY = "playshelf"
ENTRY = {"name": "Pulka", "url": "https://pulka.boreale.dev/", "utm": "pulka", "repo": "boreale-labs/Pulka"}
SITES = [(title, [{**s, **ENTRY} if s["key"] == KEY else s for s in group]) for title, group in boreale.read_sites()]


def site(url: str = None) -> boreale.Site:
    """This site, served at `url` (its address in the list by default)."""
    return boreale.Site(KEY, url, sites=SITES)


def copy_mark(out: Path) -> None:
    """Pulka's mark over the one boreale-site has for this site (after copy_assets)."""
    shutil.copy(ROOT / "branding" / "mark.svg", out / "assets" / "marks" / f"{KEY}.svg")
