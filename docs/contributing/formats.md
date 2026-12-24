# File formats

Part of the [contributor's guide](../../CONTRIBUTING.md).

Every file one version of Pulka writes and another reads (an older one after going back, a newer one after an update, the simulator, another program) carries a whole number, its **schema**:

- Adding a field keeps the schema; a field that changes meaning, unit or type, or goes away, takes the next one.
- A reader skips the fields it does not know, and treats a newer schema as no file at all (the defaults, or the copy it had), never as an error. A file written before it had a schema counts as schema 1.
- A file of a newer schema is never written over: Pulka works in memory and leaves it as it is.
- A file Pulka writes again keeps the keys it does not know, so going back to an earlier build loses nothing.
- A file published to installed versions keeps its old schema published while they read it (`compat.json`).
- Each reader has its tests: no schema, a newer one (ignored, the file left intact), an unknown field (kept when written again).

The schema is one named constant per format, never a number repeated in the code. Paths are under `sd:/config/pulka/` (`./pulka_data/` for the desktop simulator).

| File | Schema | Its constant | Read and written by | Newer schema |
|---|---|---|---|---|
| `config.json` | `"schema"`, 1 | `config::SCHEMA` (`web/simulator.js`'s `CONFIG_SCHEMA` the same, `tools/check_resources.py` checks it) | `source/util/config.cpp`, `web/simulator.js` ([its keys](../config.md)) | Defaults in memory, the file not written |
| `servers.json` | `"schema"`, 2 (1 is carried over once, `source/library/old_servers.cpp`) | `lantern_kit::SERVERS_SCHEMA` | the kit's `lantern_kit/servers.cpp` | No servers, the file not written; the keys not known kept as they are. A signed-in server's `asked`: the scopes asked for when it signed in (absent: before the account was one), which tells an access to renew from one the server limits. Beside the list, `device`: this console's name on the servers (`lantern_kit::load_device_name`) |
| `lantern.json` (each paired server's token, device key and pinned key, sealed) | `"schema"`, 1 | `lantern_kit::CREDENTIALS_SCHEMA` | the kit's `lantern_kit/credential_store.cpp` | Not paired, the file not written; the keys not known kept as they are |
| `backups.json` (the server the user agreed to send Pulka's encrypted backups to, the last one sent) and `sd:/config/boreale/backup_key.json` (their key, sealed for the console, shared with the other Boréale homebrews) | `"schema"`, 1 | `lantern_kit::CHOICE_SCHEMA`, the kit's | the kit's `lantern_kit/backup_choice.cpp`, `lantern_kit/key_vault.cpp` | No server agreed to, no key used; the file not written |
| `seen_messages.json` (by server, the messages seen here and not said to it yet, only while the account agreed) and `sd:/config/boreale/messages.json` (*Message settings*, shared with the other Boréale homebrews) | `"schema"`, 2 and 1 | `seen_messages::SCHEMA`, `message_settings::SCHEMA`, the kit's | the kit's `util/seen_messages.cpp`, `util/message_settings.cpp` | Read as none, or as the defaults; the file not written |
| `sharing.json` (*Sharing with the server*: what was agreed to for each server, refused, or stopped and not told to it yet) and `sd:/config/boreale/console_ids.json` (the random id this console has on each server, shared by the Boréale homebrews) | `"schema"`, 1 | `SHARING_SCHEMA` and `CONSOLE_IDS_SCHEMA`, the kit's | the kit's `lantern_kit/sharing.cpp` | Nothing asked nor sent; the file not written |
| An encrypted backup of Pulka on a Lantern server, once opened: a zip of `manifest.json`, `settings.json` (keys of `config.json`, the list in `source/util/own_backup.cpp`: no address, token nor key), `wishlist.txt`, `not_interested.txt` | the pack's `"schema"`, 1; `settings.json`'s, 1; the lists' line | `backup_pack::SCHEMA`, `own_backup::SCHEMA`, `library::IDS_SCHEMA` | the kit's `util/backup_pack.cpp`, `source/util/own_backup.cpp`, `source/action/server_backup_flow.cpp` | Refused whole, nothing changed; an entry not known is passed over |
| `homebrew.json` (what is installed from a server's homebrew) | `"schema"`, 1 | `SCHEMA` in `source/homebrew/install.cpp` | `source/homebrew/install.cpp` | Nothing installed, the file not written; a newer schema read as empty and never written over |
| `peers.json` (this console's uid as a peer, each paired server's grant key, the files it holds whole, the private key of its certificate sealed for the console, the consoles its user pinned: `pins`, by uid, each with `mode` (`tls` or `plain`), `spki`, `name`, `since`) | `"schema"`, 1 | `SCHEMA` in `source/lantern_app/peer_book.cpp` | `source/lantern_app/peer_book.cpp` | Nothing held, the file not written; the keys not known kept as they are, those of a pin and a pin of an unknown mode too (that console is asked about again); a newer schema read as empty and never written over |
| `placed.json` (what was placed under `/Games/` for a launcher: a `nup`'s app id, version and files) | `"schema"`, 1 | `PlacedBook::SCHEMA` in `source/lantern_app/nup_place.hpp` | `source/lantern_app/nup_place.cpp`, `source/action/download_job.cpp` | Nothing placed, the file not written; a newer schema read as empty and never written over; unknown keys of the file and of a record written back; a path outside `/Games/` is never deleted |
| `queue.json`, with each job's install journal (a `nup` job adds `place` and `place_split`, additive keys) | `"schema"`, 1 (the journal's own `"schema"`, 1) | `download::QUEUE_SCHEMA`, `download::JOURNAL_SCHEMA` | `source/download/queue.cpp` | An empty queue, the file not written; a job of a newer journal not taken up (failed, its journal kept) |
| `seen.json` | `"schema"`, 1 | `SCHEMA` in `source/library/seen.cpp` | `source/library/seen.cpp`, `source/action/insights.cpp` | Not read, not written |
| `news.json` (the games the bell told new or trending, from Atlas' `changes.json`) | `"schema"`, 1 | `library::TellBook::SCHEMA` | `source/library/news.cpp`, `source/activity/insight_notices.cpp` | Read as none (a game may be told again), not written |
| `nlib/facts.json` | `"schema"`, 1 | `SCHEMA` in `source/library/facts.cpp` | `source/library/facts.cpp`, `source/action/nlib_flow.cpp` | Not read, not written |
| `wishlist.txt`, `not_interested.txt`, `rebuilt.txt` (the base games installed from a package stored compressed and not signed by Nintendo, whose update is inside them: no official update is offered) | a first line `schema=1` (none: 1) | `library::IDS_SCHEMA` (`library/boreale-kit/source/util/text_schema.hpp` reads the line) | `source/library/seen.cpp`, `source/action/wishlist.cpp`, `source/action/not_interested.cpp`, `source/action/rebuilt.cpp` | Empty, not written |
| `sd:/config/boreale/apps/pulka.conf` (shared with the other Boréale homebrews) | a line `schema=1` (none: 1) | `BL_APP_SCHEMA` (boreale-link) | `source/action/shared_bell_logic.cpp` (Pulka's own, at each start when something changed); the others read it | Read, never written over; unknown keys kept |
| `sd:/config/boreale/cache/` (`cache.conf`, `names.txt`, `icons/<ID>.jpg`; shared with the other Boréale homebrews) | a line `schema=1` in `cache.conf` and `names.txt` | `BL_CACHE_SCHEMA` (boreale-link) | `source/action/installed_flow.cpp`: the names and icons the Library reads from the console, kept for the others (PlayGuard and its agent read them) | `cache.conf` of a newer schema: the cache left alone; `names.txt` of a newer one: not read, not written over; unknown keys and lines kept |
| `sd:/config/boreale/notices/pulka.json`, and the other homebrews' (shared bell) | `"schema"`, 1 | `BL_NOTICES_SCHEMA` (boreale-link) | the kit's `action/shared_bell_logic` and `action/notices`: Pulka writes its own when its bell changes (each entry's route: the tab where it is dealt with, which `--open=<tab>` opens) | No notices from it; its own never written over; unknown members kept |
| `boreale/<id>/pulka/state` on the broker (retained; the downloads' counts, the running one's game and progress, the last `failure` with its `cause`, the last game installed, the SD card's room, the version, the `orders` this build takes; read by the Home Assistant integration) | `"schema"`, 1 | `link_state::STATE_SCHEMA` | `source/link/link_state.cpp` (written through the agent by `source/action/link_flow.cpp`), boreale-ha | Skipped by the integration, which shows nothing of it |
| `boreale/<id>/pulka/event` on the broker (not retained; a download finished or failed, the queue emptied: `event_type`, `ts`, `title`, `reason` (technical, in English), `cause` (a code: `download::cause_name`), `pending`; read by the Home Assistant integration) | `"schema"`, 1 | `link_state::EVENT_SCHEMA` | `source/link/link_state.cpp` (written through the agent by `source/action/link_flow.cpp`), boreale-ha | Skipped by the integration, which tells nothing of it; an event the agent could not take is tried again for a few turns, then dropped |
| `previous_build.json`, `boot_check.json`, `went_back.json` | `"schema"`, 1 | `rollback::SCHEMA` | `library/boreale-kit/source/util/rollback.cpp` | Read whatever the schema: the build gone back to is older by design, so a key is only ever added |
| `migrations.json` | `"schema"`, 1, and its `level` | `migrations::SCHEMA` | `library/boreale-kit/source/util/migrations.cpp` | A later build's level set back to this one's, so that build runs its steps again |
| `github_token` | a `v1:` prefix (`util/secret_box`) | `secret_box`'s prefix | `library/boreale-kit/source/util/github_auth.cpp` | Signed out, the file left as it is |
| `cache/dev_builds.json` | `"schema"`, 1 (`"version"` before, still read) | `dev_builds::CACHE_SCHEMA` | `library/boreale-kit/source/util/dev_builds.cpp` | Fetched again (a cache) |
| `titledb/<hash>/state.json` | `"schema"`, 1 | `titledb::STATE_SCHEMA` | `source/titledb/store.cpp` | Fetched again (a cache) |
| `titledb/<hash>/titles-*.pack`, `icons-*.pack` | CyberFoil-DB's magic and version (`CFTITLE1`, `CFICONP1`) | `source/titledb/pack.cpp` | `source/titledb/pack.cpp`; both opened before `state.json` names them | Refused, the packs in use kept |
| `cache/*.json` of [Atlas](https://github.com/boreale-labs/Atlas) (`popular.json`, `games.json`, `similar.json`, `editions.json`, `upcoming.json`, `reach.json`, `also.json`, `changes.json`, `index.json`), and `resources/data/`'s copies of `popular.json` and `games.json` (refreshed by `tools/atlas_copies.py`, which takes only Atlas' schema 1 for the Switch, and a `games.json` with titledb's names) | `"schema"`, 1 | `library::ATLAS_SCHEMA` | `source/library/popular.cpp`, `signals.cpp`, `changes.cpp`, `insights_index.cpp` | Refused, the copy Pulka had kept |
| `compat.json`, `compat-1.json` (each release's assets) | `"schema"`, 1 | `update::COMPAT_SCHEMA` (`tools/gen_compat.py`'s `SCHEMA` the same, checked when it runs) | written by `tools/gen_compat.py`, read by `library/boreale-kit/source/util/update.cpp` | A build fetches `compat-<its schema>.json`, then `compat.json`, which stays at schema 1 for the builds that read only it |
| The web simulator's kept state (IndexedDB) | one database per deployment, named after the page's folder | `SimLogic.keptDatabase` | `web/simulator.js` | Each deployment its own: one never reads another's files |
| boreale.dev's `versions.json` (the website's menu) | `"schema"`, 1 with `"projects"` | boreale-site's `VERSIONS_SCHEMA` (`library/boreale-site`) | `tools/build_site.py` (boreale-site's `latest_versions()`, `read_versions()`) | No versions in the menu |

## What it kept as PlayShelf

The app was called PlayShelf (`sd:/config/playshelf/`, secrets sealed under that name). `source/util/from_playshelf.cpp` says what of it moves to `config/pulka/`; the kit's `util/app_rename` moves it before anything is read, a file at a time, and seals the secrets again. A start cut anywhere is taken up at the next one.

- Another homebrew keeps its files in the same folder: only the names of the plan are looked at, and those both apps could write are read first, to tell ours by its content. Everything else stays.
- A file already in `config/pulka/` is never written over.
- When the key that opens the secrets cannot be moved, the app stops and says so rather than make a new one.
- Then migration step 4 (`source/main.cpp`) replaces the earlier name in what was moved and in the shared files, and the earlier `.nro` goes once this one has drawn its first screen, if its name and author are ours.

All of it goes with the first release after 1.0.0. Tests: `tests/from_playshelf/`, cut at every change of the card.

## Exported lists

The Library's *Export* writes tables that Pulka never reads back: `exports/<list>_<date>_<time>.<csv|json|xlsx|pdf>`, made by `source/action/export_logic.cpp` and the kit's `util/table_export*.cpp`. The JSON carries `"schema"`, 1 (`table_export::detail::JSON_SCHEMA`), and names each cell by a key that is neither translated nor renamed: a program may count on them. A figure not known is `null` and a word not known `""` (an empty cell in the other formats), never 0 nor `no`. In JSON, `yes`, `no`, `update` and `dlc` are the same in every language; the other formats have the app's words.

| List | Keys |
|---|---|
| `library_…` (the games as shown) | `name`, `title_id`, `version`, `update_available` (`""`: in no catalogue read), `dlcs`, `dlcs_missing`, `size_mb` (rounded up), `play_min`, `last_played` |
| `to_get_…` (a row for an update, one for a game's add-ons) | `name`, `title_id`, `kind` (`update`, `dlc`), `version` (the update's), `count` (the add-ons missing), `on_server` (`no`: an update the title databases know and no server has) |
| `wishlist_…` | `name`, `title_id`, `installed`, `on_server` |
| `homebrew_…` (those installed from a server) | `name`, `id`, `version` (`""` when its install was cut), `available_version` |

Nothing of a server (its name, address or id), of the console or of its users goes in them; `tests/export_logic/` checks it in the four formats.

Formats that are not ours (a Lantern server's answers, which the SDK reads, CyberFoil-DB's manifest, Nlib API, GitHub's) carry no schema of ours: they are read with the same care, an unknown field skipped and an unexpected shape read as nothing.
