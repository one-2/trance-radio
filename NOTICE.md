# Licences and notices

The code in this repository is GPL-3.0-or-later (`LICENSE`).

The player and the web page link the TranceTracker engine
(https://github.com/one-2/TranceTracker, commit in `engine.pin`), a fork of PocketTracker,
GPL-3.0-or-later. This repository holds no copy of its source.

**AGPL part.** The MONO (SH-101) instrument, which plays the bass, includes Mz101 by simozzer under
AGPL-3.0 (no "or later"): `engine/native/synths/va/mono/mz101/`. Those files stay AGPL-3.0. So every
binary of this project (player, `.wasm`) needs:

- the AGPL-3.0 text (`engine/native/synths/va/mono/mz101/LICENSE`),
- these notices and the engine's (`engine/CREDITS.md`, `engine/THIRD-PARTY-NOTICES.md`),
- its complete corresponding source.

AGPL-3.0 section 13: if you change the program and people use it over a network, offer them your source.
If you host the web page for other people, give them access to the source of this repository and of the
engine. Both repositories are public.

This is an engineering reading, not legal advice.

**Drum samples.** The files in `sounds/` are CC0-1.0 (`sounds/LICENSE-CC0.txt`, origins in
`sounds/SOURCES.tsv`). They are in the program and the `.wasm`.
