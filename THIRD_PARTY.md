# Third-party work

## Manhattan, by Blendi

<https://patch.gg/games/blendi/manhattan>, fetched from
<https://git.patch.gg/blendi/manhattan.git> at configure time and not stored in
this repository.

**Built binaries contain Blendi's data.** The build embeds these files, unchanged,
in the app and in the test executables:

- `data/world.pak` and `data/world-index.json`: the game's packed world data.
- `data/relief.bin`: ground heights, from New York City and State survey data.
- `data/city.json` and `data/soho.json`: the shoreline, street names and SoHo
  buildings, mostly from New York City open data.
- `LICENSE`, `NOTICES.md` and `ASSET_NOTICES.json`: Blendi's licence and notices,
  so that they travel with the data. The app does not show them yet.

Blendi's original code, documentation and project-owned art are under the MIT
License, Copyright (c) 2026 Blendi. Copies and substantial portions, including
code ported from it, must keep that copyright and permission notice.

The MIT License does not cover everything in that repository. It also has
third-party data, art and code under their own terms, among them:

- [OpenStreetMap](https://www.openstreetmap.org/copyright) data, © OpenStreetMap
  contributors, under the
  [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/).
- Motion data from Ian Mason's
  [100STYLE](https://www.ianxmason.com/100style/), under
  [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Blendi aligned,
  averaged and blended the strides.
- New York City open data and other public records, whose sources ask for their
  own credits and disclaimers.

The full terms are in the fetched repository:

- `LICENSE`: the MIT License.
- `NOTICES.md`: what it covers, and what must travel with the game.
- `ASSET_NOTICES.json`: the sources, licences and changes of each data file.
- `credits.html`: the credits the game shows, which `NOTICES.md` refers to.

Read them before distributing a built binary, or anything else that contains
Blendi's files or data made from them. `credits.html` is not embedded. Some entries there have unknown or unconfirmed terms.

## Libraries

[CPM.cmake](https://github.com/cpm-cmake/CPM.cmake) is included as
`CMake/CPM.cmake` under the MIT License, whose notice is in the file. eacp,
MakeASound and EACPModels are fetched at configure time, with what they depend
on, and carry their own licences.
