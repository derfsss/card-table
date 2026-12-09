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
