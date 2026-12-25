# Homebrew sources

A source is a list of homebrew that somebody publishes on a website. Pulka reads [Bivouac](https://boreale-labs.github.io/Bivouac/) from the first start: the index of the Boréale project, which opens every file it lists and says what it found. You can add other sources in the same format. No library server is needed for them.

## Where they show

In the **Catalogue** and the **Library**, choose **Homebrew**. The homebrew of your servers and of your sources is side by side; the first pill keeps one of them only, the next one a category. The name of its source is written on each homebrew that does not come from Bivouac. The same homebrew in two sources has two lines: they are two files.

The order is the quality level, best first: Summit, Ridge, Trail, Valley. **Sort and filter** has the others.

## Before you install

A homebrew can do anything on the console. Its page says the known risks first, the gravest on top, each with how to protect yourself. They are said again before the install.

| What is said | What it means |
|---|---|
| Brick risk | It can keep the console from starting. Pulka asks a second time, by holding a button. |
| Security risk | It opens the console or its data to others. |
| Crash risk | It can freeze or stop, or was made for another system version. |
| Risks not checked | Nobody has looked. It is neither a bad sign nor a promise. |
| No known risk | Somebody looked and found none. That is not a promise. |

## Install and update

The file comes from its author's own page. Pulka checks its size and its SHA-256 against what the source gives before it writes anything, and installs nothing when they differ. What a homebrew needs is offered with it. A settings file already in `sd:/config/` is never written over. A path outside `sd:/switch/` and `sd:/config/` is shown first. A file Pulka cannot open (a `.7z`) is left to you: its page opens as a QR code.

- **Updates** come from the source the homebrew was installed from, never from another. **Update all** takes the servers' and the sources'.
- **Restart**: a homebrew that starts with the console works after a restart. Pulka says so.
- **No longer in its source**: it stays on the SD card and still works, without updates.
- **Installed by hand**: Pulka recognises the very file a source has and can **follow its updates**. When only the name matches, it asks before it replaces anything.
- **No longer maintained**: the page puts the replacements on top, the best rated first.

## Your camp, between the phone and the console

"My camp" is the list of homebrew you keep on Bivouac's site. In the menu of the homebrew, **My Bivouac camp** passes it both ways by QR code.

- **Send to the phone**: the code holds the homebrew installed here that Bivouac lists. Scan it, and Bivouac opens them on the phone. Past some ninety homebrew, the code holds the first ones and the screen says so.
- **Receive from the phone**: scan the code, then confirm on the phone. The phone must be on the same local network. The console then shows what came with the risks of each. Nothing is ticked: you choose, then the same questions as for any install follow, a brick risk being confirmed twice.

To receive, Pulka listens on the local network only while that screen is open, five minutes at most, for one camp, with a random code drawn each time. It takes a list of names from it and nothing else. That connection is not encrypted: somebody on the same network could read those names.

## Add a source

*Connections › Homebrew sources › Add a source* takes an `https://` address. Pulka reads it, then shows its name and its site before you accept. Bivouac checks nothing of the other sources: add only those of people you trust.

Each source can be turned off, read again or removed; Bivouac can be turned off only. Pulka reads a source once a day at most, and keeps the last copy for when it does not answer. When a source says it moved, Pulka asks before it follows. The list is in `sd:/config/pulka/sources.json`.

## Publish a source

A source is a few JSON files on any website: [the format](https://github.com/boreale-labs/Bivouac/blob/main/docs/source.md) is open. Pulka lists nothing that serves piracy, and never installs itself from a source.
