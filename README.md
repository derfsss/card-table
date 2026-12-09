# Card Table

Classic card games for **Windows**, **Linux** and **AmigaOS 4**, written in
C++20 with SDL 3.

Card Table brings fifteen of the best-known traditional card games together
in one program. Pick a game, choose who plays (people at the same screen,
computer players, or both), adjust the rules to the way you play them, and
deal. Every game has a step-by-step tutorial for anyone new to it.

![The Card Table launcher](docs/screenshot.png)

> **Status: beta.** All fifteen games are complete and tested. There are no
> release packages yet; build from source (see below).

## Features

- Fifteen games in four families: trick-taking, rummy, solitaire and
  shedding.
- Computer players at three levels (Beginner, Normal, Expert). They see only
  what a person in their seat would see; Experts think ahead by playing out
  possible hands.
- Hot-seat play for several people at one screen, with a "pass the screen"
  cover so nobody sees another player's cards.
- The common rule variations of each game as options, each with a one-line
  explanation and **Reset to standard rules**.
- A tutorial for every game: a tour of the table, every computer move
  explained as it happens, help on your turn, and **Suggest a move**.
- The full rules of each game in the program (**How to play**).
- Undo in the solitaire games, automatic saving in every game, sound
  effects, and windowed or full-screen play at any size.
- A deterministic rules engine: a game replays identically on every system.

## The games

| Family | Game | Players | In short |
|---|---|---|---|
| Trick-taking | [Hearts](docs/rules/hearts.md) | 3–5 | Avoid taking hearts and the Queen of Spades. |
| | [Spades](docs/rules/spades.md) | 4 | Partners bid and take tricks; spades are always trumps. |
| | [Oh Hell](docs/rules/ohhell.md) | 3–7 | Bid exactly how many tricks you will take. |
| | [Whist](docs/rules/whist.md) | 4 | The classic partnership game of tricks and trumps. |
| | [Euchre](docs/rules/euchre.md) | 4 | Partners, a short deck and the bowers. |
| Rummy | [Gin Rummy](docs/rules/ginrummy.md) | 2 | Form sets and runs, then knock. |
| | [Rummy 500](docs/rules/rummy500.md) | 2–6 | Meld from the discard pile; first to 500. |
| | [Canasta](docs/rules/canasta.md) | 2–4 | Partners build melds of seven with two packs. |
| Solitaire | [Klondike](docs/rules/klondike.md) | 1 | The classic patience: build the foundations up. |
| | [FreeCell](docs/rules/freecell.md) | 1 | Every card face up, and four free cells. |
| | [Spider](docs/rules/spider.md) | 1 | Build runs from King to Ace with two packs. |
| Shedding | [Crazy Eights](docs/rules/crazyeights.md) | 2–6 | Match the suit or rank; eights are wild. |
| | [Go Fish](docs/rules/gofish.md) | 2–6 | Ask for cards and collect books of four. |
| | [Cheat](docs/rules/cheat.md) | 3–6 | Play cards face down and call the bluffs. |
| | [President](docs/rules/president.md) | 3–7 | Climb the ranks by shedding your cards first. |

Each game's page gives its full rules, how to play it on screen, its rule
options, how its computer players play, and where Card Table departs from
its source. The same rules are shown in the program under **How to play**.

## Getting started

### The launcher

The games are listed on the left by family. Choosing one shows its page:

- **Players:** set the number of players (where the game allows a choice),
  and make each seat a **Person** or a **Computer** at Beginner, Normal or
  Expert. Click a name to change it.
- **Rules:** each rule option with a short explanation. Click an option to
  change it; changed options are highlighted, and **Reset to standard
  rules** puts them all back.
- **How to play:** the full rules of the game.
- **Tutorial:** learn the game step by step (see below).
- **Play:** deal a new game.

**Continue** at the bottom left resumes the game you were last playing, and
**Settings** holds the options for all games. Every choice is remembered for
next time.

### At the table

The line at the top of the screen always says what to do next. Your cards are
at the bottom; click a card to play it or to select it, and use the buttons
above your hand. Cards you can't play are greyed out. The scores are in the
panel at the top left, and every move is written in the log at the bottom
right. **Rules** shows the rules at any time, and **Menu** leaves the game
(it is saved) or opens Settings.

When two or more people play at one screen, a cover asks everyone else to
look away before each person's turn.

### Tutorials

![The Hearts tutorial](docs/screenshot-tutorial.png)

A tutorial deals a hand chosen to show the game's main moves, with you
against Beginner computer players and the standard rules:

1. A short tour points out each part of the table.
2. After each computer move, a box explains what happened. Press **Next** to
   go on.
3. On your turn, the box explains what is going on and what you may do.
   **Suggest a move** shows what a Normal computer player would do, and **Do
   it for me** plays it.

**Hide** puts the box away and lets the game play on normally.

### Settings

| Tab | Setting |
|---|---|
| Display | Full screen or window; vertical sync |
| Sound | Effects volume |
| Game | Computer speed (Slow, Normal, Fast, Instant); whether end-of-hand summaries wait for you; your name |

Changes take effect when you press **Apply**. At **Instant**, the computer
players make all their moves at once until it is your turn.

### Controls

| Key or action | Effect |
|---|---|
| Left-click | Select or play a card, press a button |
| Right-click | Clear the cards you have selected |
| Enter | Continue after a summary; Next in the tutorial |
| Esc | Game menu; closes a window |
| Mouse wheel, Up/Down, Page Up/Page Down | Scroll the rules |
| F11 | Toggle full screen |

### Saves and settings

The game in progress is saved after every move; **Continue** picks it up
again. Saves and settings are kept in your user folder:

| System | Folder |
|---|---|
| Windows | `%APPDATA%\Card Table\` |
| Linux | `~/.local/share/Card Table/` |
| AmigaOS 4 | `ENVARC:Card Table/` |

Only one copy of Card Table runs at a time.

## Building from source

Card Table needs a C++20 compiler, CMake 3.20 or newer and SDL 3.2 or
newer. Its shared game library,
[tabletop-kit](https://github.com/derfsss/tabletop-kit), is a git submodule:

```sh
git clone https://github.com/derfsss/card-table.git
cd card-table
git submodule update --init
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/cardtabletests      # rule tests and computer-player test games
./build/cardtable           # CardTable.exe on Windows
```

The program and its `assets` folder (copied next to it by the build) must
stay together.

- **Windows:** build with MSYS2 (UCRT64) and its `mingw-w64-ucrt-x86_64-sdl3`,
  `mingw-w64-ucrt-x86_64-cmake`, `mingw-w64-ucrt-x86_64-ninja` and
  `mingw-w64-ucrt-x86_64-gcc` packages.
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

### Tests

`cardtabletests [games] [game-id]` runs every game's rule tests, then plays
`games` test games (default 6) for each number of players and each rule
option. A test game plays computer players against each other, with a
random clicker in one seat, and checks that every move is legal, that no
player can see hidden cards, that saved games load exactly, and that every
game ends.

The program also has options for testing:

| Option | Effect |
|---|---|
| `--demo GAME SEED [SPEED]` | Watch computer players (speed 3 is Instant) |
| `--play GAME SEED [PLAYERS]` | Play straight away against computer players |
| `--tutorial GAME [N]` | Start the tutorial, pressing Next or Do it for me N times |
| `--shot FILE SECONDS` | Save a screenshot (BMP) after SECONDS and quit |
| `--prefs FOLDER` | Keep settings and saves in FOLDER |

### Project layout

| Path | Contents |
|---|---|
| `src/cards/` | Cards, the `Match` interface every game implements, saves, table layout |
| `src/families/` | Code shared within a family (tricks, rummy, solitaire, shedding) |
| `src/games/` | One file per game, and the game list |
| `src/ui/` | The launcher, the table screen, settings and the tutorial |
| `tests/` | The test runner and each game's rule tests |
| `docs/rules/` | Each game's rules page, also shown in the program |
| `docs/DESIGN.md` | How the program is built: the `Match` interface, settings, tutorials |
| `tools/` | Scripts that generate the card art and sound effects |
| `kit/` | tabletop-kit (submodule) |

## Rules sources

The rules pages are Card Table's own wording. Each names its source: the
descriptions at [pagat.com](https://www.pagat.com/) for the multi-player
games, and Wikipedia for the three solitaire games.

## Licence

Card Table is released under the BSD 3-Clause License; see
[`LICENSE`](LICENSE). Third-party components (SDL 3, the DejaVu fonts, and
the runtime libraries of a Windows build) are listed in
[`THIRD-PARTY-NOTICES.md`](THIRD-PARTY-NOTICES.md).

The card art and sound effects are original, generated by the scripts in
`tools/`.
