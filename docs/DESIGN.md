# Card Table: design

A collection of classic public-domain card games in one program, for
Windows, Linux and AmigaOS 4. A launcher lists the games; the player picks
one, sets up the seats (human or computer, with a skill level) and plays.
Network play comes later, for every game at once.

## Structure

```
kit/                 tabletop-kit (git submodule): random numbers, SDL 3
                     front end, later network play
src/cards/           shared by every game: Card, Deck, the Match interface,
                     the game registry, saves, card drawing
src/families/        one shared engine per family of games
  tricks/              trick-taking: deal, pass, follow suit, tricks
  melds/               rummy: draw, discard, sets and runs, laying off
  solitaire/           piles, moves, undo
  shedding/            playing out your hand, claims and challenges
src/games/<game>/    one folder per game: its rules, computer player,
                     options and rules text. Each is its own library target.
src/launcher/        the game list, seat set-up, settings
tests/               rule tests and computer-vs-computer soak tests
tools/art/           generates the card faces, backs, suits and table
docs/rules/          one rules sheet per game, with its source
```

Each game is a library target with one line in the registry, so a new
game is a new folder plus that line. The whole collection is still one
program, built once per system.

## The Match interface

Every game implements the same interface, so the launcher, saves, replays,
computer players and (later) network play work for all of them unchanged:

- `waitingOn()`: the seats that must act now. **A set, not one player:**
  in Hearts everyone chooses their pass at once, and in Cheat anyone may
  challenge.
- `isLegal(action)` / `apply(action)`: every change goes through
  `apply()`, which refuses illegal moves.
- `viewFor(seat)`: what one seat may see. Hands are hidden in almost every
  game, so the game screen draws **only from a view**, never from the
  match itself. Network play sends views, and computer players see only
  their own.
- Options: each game lists its rule options (name, one-line explanation,
  choices, default). The launcher draws the set-up screen from that list,
  including **Reset to standard rules**, so no game needs its own options
  screen. The chosen options are saved with the game.
- Actions are `{type, seat, args...}` with a one-line text form, used for
  saves now and network messages later.
- All shuffling comes from one seeded generator (the kit's `Rng`), so a
  seed plus the action list replays a game exactly on every system.
  Computer players never draw from the match's generator: any randomness
  they need comes from their own.

## Settings and rule options

Two levels, as in Pioneer:

- **Settings** (the Settings window, from the launcher or the in-game Menu)
  apply to every game: full screen, vertical sync, effects volume, computer
  speed, hand summaries, your name. Changes wait for Apply; Reset defaults
  resets the open tab.
- **Rule options** belong to one game (`GameInfo.options`) and are set on its
  page in the launcher, each with a one-line help and "Reset to standard
  rules". A game never adds an option for something that is a setting.

Computer speed works as in Pioneer: 1.1 s, 0.55 s, 0.18 s or no wait
between computer moves (Slow, Normal, Fast, Instant). At Instant up to 400
computer moves run each frame, stopping as soon as a person has something to
do; autosave and sounds happen once a frame, not once a move. In a game with
no person playing, end-of-hand summaries close by themselves (at once at
Instant), so `CardTable --demo GAME SEED 3` plays whole games at full speed.

## Tutorial

Every game has a step-by-step tutorial (launcher: Tutorial). It is the
game's `tutorialSeed` deal with its `tutorialOptions` (empty: the defaults), the player against Beginner
computers. The screen does the work; each game gives two texts:

- `tutorialTour(viewer)`: the tour before the first move, one note at a time,
  each pointing at a zone id of `scene()` or at the program's parts
  (`kPointSidebar`, `kPointLog`, `kPointPrompt`, `kPointButtons`,
  `kPointTags`). Start with the aim of the game, then the table, then how a
  turn goes.
- `tutorialHelp(seat)`: on the player's turn, what is going on and what they
  may do now, for this exact moment (what must be followed, what's allowed
  and why, a rule of thumb). Plain words; no need to name the best move.

Then after each computer move the box shows what happened (the new log
lines) and waits for Next; moves made at the same time as the player
(passing) are shown as "Just now" in the help instead. "Suggest a move" asks
the Normal computer and describes its move in the log's words; "Do it for
me" plays it. Hide turns the box off and the game plays on as usual.

The soak checks that each game gives its own tour (not the generic one),
that each note points at a zone on the screen, that the help is never empty,
and plays the tutorial deal. Check by eye with
`CardTable --tutorial GAME N --shot file.bmp SECONDS` (presses Next or Do it
for me N times). On Windows run the program from PowerShell: the Bash
tool's sandbox stops it reading its assets.

## The header

Every game screen has a header, the top strip (y 0..32), which belongs to
the program, not the game: the game's name on the left (with "Tutorial" in
tutorial mode), then a solo game's own buttons, the prompt in the middle
(made smaller or cut short when it doesn't fit), and Menu, Rules (and for
solo games Undo, Info) on the right. A game's scene never draws there.

## Hot-seat play

When two or more people share one screen, the screen shows a "Pass to
<name>" cover between their turns, so nobody sees another player's hand.
With one human and computer players, no cover is needed.

## Order of work

1. Move Pioneer Strategy Game's game-neutral display code into
   tabletop-kit (`tabletop::ui`), and check it there.
2. The shared card code, the Match interface and the launcher.
3. **Milestone 1: Hearts, playable end to end** against computer players.
4. Klondike, to test single-player games, dragging cards and undo.
5. The rest of the first release, family by family:
   - trick-taking: Spades, Oh Hell, Whist, Euchre
   - rummy: Gin Rummy, Rummy 500, Canasta
   - solitaire: FreeCell, Spider
   - shedding and party: Crazy Eights, Go Fish, Cheat, President
6. Network play in tabletop-kit, then switched on for every game.

Each game gets a rules sheet in `docs/rules/`, written from a published
description (pagat.com or similar) that it names, before its code.
