# Release summaries

One short summary per release, `<version>.md` (`1.1.0.md`, no `v`), written by hand. It is shown

- **in the app**: the build bundles it, and *What's new*, after an update, shows it as cards, with the full list of changes a press away;
- **at the top of the release's page** on GitHub, which *About › Release notes* and the app's update screen read.

Without one, the app shows the version's `CHANGELOG.md` entry, and the page has the lists alone (or a summary by a language model, below).

## Writing one

Write it in a pull request while the `chore(main): release X.Y.Z` pull request is open (its title gives the version), and merge it **before** that one: the build of the tag bundles the file.

```markdown
### 🌟 Highlights

A sentence or two on what this release is about.

* 📚 **Catalogue**: what someone who uses the app notices.
* ⬇️ **Downloads**: one bullet per change worth telling, related ones together.

What the reader has to do or know, if anything.
```

- Start with the `### ` heading. English only, as the changelog.
- What a user notices, not one line per pull request: no tests, CI or refactoring, no links, no pull request numbers. One to eight bullets, fewer for a small release.
- Open each bullet on one emoji, then a bold word or two and a colon: the console draws a card, with the emoji as its icon. Only those of [`resources/img/emoji/`](../../resources/img/emoji/README.md) have one; `python3 tools/check_resources.py .` warns about the others.
- A paragraph after the last bullet becomes an *Important* box on the page: keep it for a setting reset, a folder moved, a step to take.
- Do not end on "the full list follows": on the console it does not.

## The release's page

The release job of `build.yml` lays it out with boreale-kit's `tools/release_page.sh` (its [README](https://github.com/boreale-labs/boreale-kit/blob/main/tools/README.md#the-release-page)): the download line and the figures, the summary, release-please's lists folded (what users notice, then what contributors do), the screens that changed since the previous release, the install section, the build. The app's name and its files' come from `source/app_id.h`; its own words are here:

- `install.md`: the install section, with its `{fields}`;
- `about.md`: what the app is and who reads its notes, for the language model.

With no summary file and the `OPENROUTER_API_KEY` secret set, a language model writes the page's summary from the notes and the descriptions of their pull requests. It goes on the page only, never in the app, and says it was written automatically. Without the key, or when it finds nothing worth telling: no summary, and the release goes on.

*Actions › release-page › Run workflow* shows the page of an existing release without changing it; tick *apply* to update the release, for instance with a summary written after it.
