# BlendiNY

An unofficial native C++ port of
[Manhattan](https://patch.gg/games/blendi/manhattan), a browser game by
**Blendi**. The game, its city and its art are Blendi's work; this project is
not made or endorsed by them.

It is built on [eacp](https://github.com/eyalamirmusic/eacp) (window, input,
GPU), [EACPModels](https://github.com/eyalamirmusic/eacpmodels) (models and
renderer blocks) and [MakeASound](https://github.com/eyalamirmusic/MakeASound)
(audio).

So far the app only opens a window cleared to a colour and logs the size of the
game's embedded world data. A library loads that data, but nothing draws it yet.

## Building

Needs CMake 3.31 or later, Ninja, git and a C++20 compiler. The first configure
downloads the dependencies, about 100 MB of it Blendi's source.

```sh
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

The app is then in `build/debug/Apps/BlendiNY`: `BlendiNY.app` on macOS,
`BlendiNY.exe` on Windows, `BlendiNY` on Linux. `release` is the other preset.

Compilers without C23 `#embed`, MSVC among them, take longer over the 38 MB of
embedded game data.

To build a local checkout of a dependency instead of the fetched one, configure
with `-DCPM_<Name>_SOURCE=<path>`, where `<Name>` is `eacp`, `MakeASound`,
`EACPModels` or `BlendiManhattan`.

## Blendi's source

CMake fetches [Blendi's repository](https://patch.gg/games/blendi/manhattan/source)
with CPM, pinned to one commit, as data only: none of its scripts or build files
run, and none of its files are kept in this repository.

The build embeds the game's world data and Blendi's `LICENSE`, `NOTICES.md` and
`ASSET_NOTICES.json` in the executable, so the app needs no data files beside it.
A built binary therefore contains Blendi's data: read
[THIRD_PARTY.md](THIRD_PARTY.md) before passing one on.

To move to a newer commit, change `GIT_TAG` in
`CMake/FindBlendiManhattan.cmake` to its full hash and configure again. Check
its `LICENSE`, `NOTICES.md` and `ASSET_NOTICES.json` for changes that
[THIRD_PARTY.md](THIRD_PARTY.md) should follow.

## Layout

- `Lib/blendiny/`: the game's libraries, one folder per module. `GameData` gives
  access to the embedded files, and `World` loads the city from them.
- `Apps/BlendiNY/`: the app.
- `Tests/`: the test suites, one folder per module.
- `CMake/`: a find module for each dependency.

## Licences

This project's own code is under the [MIT License](LICENSE). Blendi's work and
the game data keep their own terms: see [THIRD_PARTY.md](THIRD_PARTY.md).
