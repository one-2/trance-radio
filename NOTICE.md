# Licences and notices

The code in this repository is GPL-3.0-or-later (`LICENSE`).

The player and the web page link the TranceTracker engine
(https://github.com/one-2/TranceTracker, commit in `engine.pin`), a fork of PocketTracker,
GPL-3.0-or-later. This repository holds no copy of its source.

**AGPL part.** The MONO (SH-101) instrument, which plays the bass, includes code from
https://github.com/lemus-dev/lemus under AGPL-3.0 (no "or later"): `engine/native/synths/va/mono/sh101/`.
Those files stay AGPL-3.0. So every binary of this project (player, `.wasm`) needs:

- the AGPL-3.0 text (`engine/native/synths/va/mono/sh101/LICENSE`),
- these notices and the engine's (`engine/CREDITS.md`, `engine/THIRD-PARTY-NOTICES.md`),
- its complete corresponding source.

AGPL-3.0 section 13: if you change the program and people use it over a network, offer them your source.
If you host the web page for other people, give them access to the source of this repository and of the
engine. This repository is private, so its link on the page does not do that for the public.

This is an engineering reading, not legal advice.
