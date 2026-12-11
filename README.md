# Card Table

Classic card games for **Windows**, **Linux** and **AmigaOS 4**, written in
C++20 with SDL 3.

Card Table brings forty-five of the best-known traditional card games together
in one program. Pick a game, choose who plays (people at the same screen,
computer players, or both), adjust the rules to the way you play them, and
deal. Every game has a step-by-step tutorial for anyone new to it.

![The Card Table launcher](docs/screenshot.png)

> **Status: beta.** All forty-five games are complete and tested. There are no
> release packages yet; build from source (see below).

## Features

- Forty-five games in six families: trick-taking, rummy, shedding,
  solitaire, family games, and pub and casino games (Cribbage, Blackjack and
  four kinds of poker).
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
| | [Black Maria](docs/rules/blackmaria.md) | 3–7 | Hearts the British way: dodge the Queen of Spades. |
| | [Spades](docs/rules/spades.md) | 4 | Partners bid and take tricks; spades are always trumps. |
| | [Whist](docs/rules/whist.md) | 4 | The classic partnership game of tricks and trumps. |
| | [Knockout Whist](docs/rules/knockoutwhist.md) | 2–7 | Win a trick each hand or you are knocked out. |
| | [Oh Hell](docs/rules/ohhell.md) | 3–7 | Bid exactly how many tricks you will take. |
| | [Euchre](docs/rules/euchre.md) | 4 | Partners, a short deck and the bowers. |
| | [Pitch](docs/rules/pitch.md) | 2–7 | Bid for High, Low, Jack and Game. |
| | [Ninety-Nine](docs/rules/ninetynine.md) | 3–4 | Bid with three of your own cards. |
| | [Pinochle](docs/rules/pinochle.md) | 4 | Partners bid, meld and take tricks with a 48-card pack. |
| | [Contract Bridge](docs/rules/bridge.md) | 4 | Partners bid a contract, then make it. |
| Rummy | [Gin Rummy](docs/rules/ginrummy.md) | 2 | Form sets and runs, then knock. |
| | [Rummy 500](docs/rules/rummy500.md) | 2–6 | Meld from the discard pile; first to 500. |
| | [Canasta](docs/rules/canasta.md) | 2–4 | Partners build melds of seven with two packs. |
| | [Kalooki](docs/rules/kalooki.md) | 2–6 | Two packs, jokers and a new contract each deal. |
| | [Shanghai Rummy](docs/rules/shanghai.md) | 3–8 | Seven contracts, buying cards out of turn. |
| Shedding | [Crazy Eights](docs/rules/crazyeights.md) | 2–6 | Match the suit or rank; eights are wild. |
| | [Cheat](docs/rules/cheat.md) | 3–6 | Play cards face down and call the bluffs. |
| | [President](docs/rules/president.md) | 3–7 | Climb the ranks by shedding your cards first. |
| | [Durak](docs/rules/durak.md) | 2–6 | Fight off every attack; the last one holding cards is the fool. |
| | [Sevens](docs/rules/sevens.md) | 3–8 | Build out from the sevens, suit by suit. |
| | [Spite and Malice](docs/rules/spitemalice.md) | 2 | Empty your pay-off pile first. |
| Solitaire | [Klondike](docs/rules/klondike.md) | 1 | The classic patience: build the foundations up. |
| | [FreeCell](docs/rules/freecell.md) | 1 | Every card face up, and four free cells. |
| | [Spider](docs/rules/spider.md) | 1 | Build runs from King to Ace with two packs. |
| | [Yukon](docs/rules/yukon.md) | 1 | Like Klondike, but any face-up card can move. |
| | [Canfield](docs/rules/canfield.md) | 1 | A reserve of thirteen and a moving base card. |
| | [Forty Thieves](docs/rules/fortythieves.md) | 1 | Two packs, ten columns, one card at a time. |
| | [Scorpion](docs/rules/scorpion.md) | 1 | Build whole suits in the columns, King down to Ace. |
| | [Pyramid](docs/rules/pyramid.md) | 1 | Pair cards that add up to thirteen. |
| | [Golf](docs/rules/golf.md) | 1 | Clear the columns, one up or one down. |
| | [TriPeaks](docs/rules/tripeaks.md) | 1 | Three peaks to clear in long runs up and down. |
| | [Clock](docs/rules/clock.md) | 1 | Go round the clock before the Kings come up. |
| | [Accordion](docs/rules/accordion.md) | 1 | Squeeze the whole pack into one pile. |
| Family games | [Go Fish](docs/rules/gofish.md) | 2–6 | Ask for cards and collect books of four. |
| | [Old Maid](docs/rules/oldmaid.md) | 3–6 | Pair your cards and don't be left with the Old Maid. |
| | [Beggar My Neighbour](docs/rules/beggar.md) | 2–4 | Turn cards over and win the pile with court cards. |
| | [War](docs/rules/war.md) | 2–4 | Higher card wins; ties go to war. |
| | [Casino](docs/rules/casino.md) | 2–4 | Capture cards from the table by pairing and building. |
| Pub and casino | [Cribbage](docs/rules/cribbage.md) | 2–3 | Fifteens, pairs and runs: peg your way round the board to 121. |
| | [Blackjack](docs/rules/blackjack.md) | 1–5 | Get closer to 21 than the dealer. |
| | [Texas Hold'em](docs/rules/holdem.md) | 2–8 | Two cards each, five shared, and the chips. |
| | [Omaha](docs/rules/omaha.md) | 2–8 | Four hole cards; use exactly two of them. |
| | [Seven-Card Stud](docs/rules/stud.md) | 2–7 | Three cards down, four up, best five wins. |
| | [Five-Card Draw](docs/rules/draw.md) | 2–6 | Bet, change up to three cards, bet again. |

Each game's page gives its full rules, how to play it on screen, its rule
options, how its computer players play, and where Card Table departs from
its source. The same rules are shown in the program under **How to play**.

## Getting started

### The launcher

The games are listed on the left, one family to a page. Turn the pages
with the arrows either side of the family's name, the dots under it, the
mouse wheel or the Left and Right keys; a family too long for the page
scrolls with the wheel. Choosing a game shows its page:

- **Players:** set the number of players (where the game allows a choice),
  and make each seat a **Person** or a **Computer** at Beginner, Normal or
  Expert. Click a name to change it.
- **Rules:** each rule option with a short explanation. Click an option to
  change it; changed options are highlighted, and **Reset to standard
  rules** puts them all back.
- **How to play:** the full rules of the game.
- **Tutorial:** learn the game step by step (see below).
- **Play:** deal a new game.

**Continue** at the bottom left resumes the chosen game's saved game, and
**Settings** holds the options for all games. Every choice is remembered for
next time.

### At the table

The line at the top of the screen always says what to do next. Your cards are
at the bottom; click a card to play it or to select it, and use the buttons
above your hand. Cards you can't play are greyed out. The scores are in the
panel at the top left, and every move is written in the log at the bottom
right. **Rules** shows the rules at any time, and **Menu** leaves the game
(it is saved) or opens Settings.

In the solitaire games you can also drag cards: press on a card, move it,
and let go where it goes. Clicking the card, then clicking where it goes,
works too.

At the end of each hand a box shows the scores over the hand just played;
press **Continue** (or Enter) for the next deal, or **Look at table** to see
the finished hand without the box (**Back to the scores** brings it back).
In the poker games it shows each hand that was shown at the showdown as
cards: the five that play outlined in gold, then the rest, with the winner's
row highlighted; Gin Rummy, Cribbage and Pinochle show their hands, melds or
crib as cards too. The result box at the end lists every player (or side)
with their final score. If you are out of the game (out of chips, knocked out) while the
computer players play on, **Skip to the end** plays the rest at once and
shows the result.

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
| Cards | The card back: blue, red, six ornate backs, or one of your own pictures |

Changes take effect when you press **Apply**. At **Instant**, the computer
players make all their moves at once until it is your turn.

#### Your own card backs

Put pictures in the `cardbacks` folder as PNG files, then choose them on the
**Cards** tab (press **Look again** if Card Table is already running). You
choose how each picture fits:

- **Fill** covers the back, trimming the picture's edges.
- **Stretch** squeezes the whole picture to the card's shape.
- **Whole picture** shows all of it, with plain bands at the sides or ends.
- **Borderless** covers the whole card to its rounded edge, trimming the
  picture's edges; best for a picture that is already a card back.

The first three put the picture inside the cream edge and gold frame of the
built-in backs.

A picture about 256 x 368 pixels, or larger in the same shape, looks best.

### Controls

| Key or action | Effect |
|---|---|
| Left-click | Select or play a card, press a button |
| Drag (solitaire) | Move cards to where you let go |
| Right-click | Clear the cards you have selected |
| Enter | Continue after a summary; Next in the tutorial |
| Esc | Game menu; closes a window |
| Mouse wheel, Up/Down, Page Up/Page Down | Scroll the rules |
| F11 | Toggle full screen |

### The program folder, saves and settings

The program folder holds only the program and its icon, with four folders
beside them:

```
CardTable/
  CardTable.exe        the program (Windows; the icon is built in)
  cardtable            (Linux, with cardtable.png beside it)
  CardTable            (AmigaOS 4, with CardTable.info beside it)
  assets/              card art, fonts, sounds and the rules
  saves/               one save for each game, e.g. hearts.sav
  settings/            cardtable.cfg (Settings), and one file for each
                       game's players and rules, e.g. hearts.cfg
  cardbacks/           your own card-back pictures (PNG), and a readme
```

The program creates `saves`, `settings` and `cardbacks` when it starts, if
they are missing. Each game in progress is saved after every move, so every game can
have its own game waiting: choose it and press **Continue**. If the program
folder can't be written to (for example, installed read-only on Linux), these
folders are made in the user's folder instead (`%APPDATA%\Card Table\`,
`~/.local/share/Card Table/` or `ENVARC:Card Table/`).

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

### Tests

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
[docs/text-audit.md](docs/text-audit.md).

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
| `docs/text-audit.md` | The text audit: checking every text stays in its box |
| `tools/` | Scripts that generate the card art, the icon and the sound effects |
| `packaging/` | The program icon for each system (from `tools/art/make_icon.py`) |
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

The card art, icon and sound effects are original, generated by the scripts
in `tools/`, except the six ornate card backs: "Colorful Poker Card Back" by
[jeffshee](https://opengameart.org/users/jeffshee), CC BY 3.0 (see
`THIRD-PARTY-NOTICES.md`).

## Gifts

Card Table is free. If you would like to send a gift, please use
[paypal.me/derfsss](https://paypal.me/derfsss).

Thank you.
