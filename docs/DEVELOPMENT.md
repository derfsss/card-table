# Developing Card Table

## Building

Card Table needs a C++20 compiler, CMake 3.20 or newer and SDL 3.2 or
newer. Its shared game library,
[tabletop-kit](https://github.com/derfsss/tabletop-kit), is a git
submodule, so clone with `--recurse-submodules` (or run
`git submodule update --init` in an existing clone):

```sh
git clone --recurse-submodules https://github.com/derfsss/card-table.git
cd card-table
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/cardtabletests          # rule tests and computer-player test games
./build/CardTable/cardtable     # CardTable.exe on Windows
```

The build puts the program in its own folder, `build/CardTable/`, with its
icon and `assets` folder: that folder is the whole program, ready to copy.

- **Windows:** build with MSYS2 (UCRT64) and its `mingw-w64-ucrt-x86_64-gcc`,
  `mingw-w64-ucrt-x86_64-cmake` and `mingw-w64-ucrt-x86_64-ninja` packages.
  The build downloads the SDL 3.4.20 source (checked against its SHA-256)
  and links it, with the C++ runtime, into `CardTable.exe`, so the program
  needs no DLLs. To build offline, unpack `SDL3-3.4.20.tar.gz` and pass
  `-DFETCHCONTENT_SOURCE_DIR_SDL3=<that folder>`.
- **Linux:** on Debian or Ubuntu, install `cmake`, `g++`, `ninja-build` and
  `libsdl3-dev`.
- **AmigaOS 4:** cross-compile in the `walkero/amigagccondocker:os4-gcc15`
  Docker image with the toolchain file from the kit:

  ```sh
  cmake -S . -B build-os4 -DCMAKE_TOOLCHAIN_FILE=kit/cmake/amigaos4.cmake -DCMAKE_BUILD_TYPE=Release
  cmake --build build-os4
  ```

`-DCARDTABLE_HEADLESS=ON` builds only the rules engine and the tests,
without SDL.

## Tests

`cardtabletests [games] [game-id]` runs every game's rule tests, then plays
`games` test games (default 6) for each number of players and each rule
option. A test game plays computer players against each other, with a
random clicker in one seat, and checks that every move is legal, that no
player can see hidden cards, that saved games load exactly, and that every
game ends. Given a game id, only that game is tested.

The tests run on every processor at once (`CT_JOBS=n` sets how many
threads), and the games and tests are compiled optimised even in a Debug
build, so the whole run takes well under a minute.

The program also has options for testing:

| Option | Effect |
|---|---|
| `--demo GAME SEED [SPEED]` | Watch computer players (speed 3 is Instant) |
| `--play GAME SEED [PLAYERS]` | Play straight away against computer players |
| `--tutorial GAME [N]` | Start the tutorial, pressing Next or Do it for me N times |
| `--shot FILE SECONDS` | Save a screenshot (BMP) after SECONDS and quit |
| `--mouse "STEPS"` | Scripted mouse, one step a frame: `m X Y` move, `d X Y` press, `u X Y` release, `w SECONDS` wait (logical 1280 x 720 positions) |
| `--prefs FOLDER` | Keep the saves and settings folders in FOLDER |

A build with `-DCARDTABLE_TEXT_AUDIT=ON` adds `--audit FOLDER`. It visits
every screen of every game with the longest names allowed, and reports any
text that goes past its box, off the screen or under something else. See
[text-audit.md](text-audit.md).

## Project layout

| Path | Contents |
|---|---|
| `src/cards/` | Cards, the `Match` interface every game implements, saves, table layout |
| `src/families/` | Code shared within a family (tricks, rummy, solitaire, shedding) |
| `src/games/` | One file per game, and the game list |
| `src/ui/` | The launcher, the table screen, settings and the tutorial |
| `tests/` | The test runner and each game's rule tests |
| `docs/rules/` | Each game's rules page, also shown in the program |
| `docs/DEVELOPMENT.md` | Building, tests and test options, and this layout |
| `docs/DESIGN.md` | How the program is built: the `Match` interface, settings, tutorials |
| `docs/text-audit.md` | The text audit: checking every text stays in its box |
| `tools/` | Scripts that generate the card art, the icon and the sound effects |
| `packaging/` | The program icon for each system (from `tools/art/make_icon.py`) |
| `kit/` | tabletop-kit (submodule) |

