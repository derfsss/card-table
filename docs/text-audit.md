# The text audit

The text audit is a special build of Card Table that checks that every
piece of text stays inside its box. It visits every screen with the
longest names allowed, and it lists every place where text runs out of
its box, off the screen, or under something drawn on top of it.

## Build and run

```sh
cmake -S . -B build/audit -DCMAKE_BUILD_TYPE=Debug -DCARDTABLE_TEXT_AUDIT=ON
cmake --build build/audit --target cardtable
build/audit/CardTable/CardTable --prefs <folder> --audit <folder>
```

Use an empty folder for `--prefs`, with `speed 3` and `effects 0` in
`<folder>/settings/cardtable.cfg`. The run is silent and leaves your own
saves and settings alone.

A Debug build is best: it also stops on an out-of-range read. The whole
tour takes about three minutes on a desktop PC. A window opens, and the
tour ignores the mouse and keys.

| Option | Effect |
|---|---|
| `--audit FOLDER` | Run the tour; the report and pictures go in FOLDER |
| `--audit-only GAME` | Only that game's pages and tables, plus Settings |
| `--audit-pictures` | Also save a picture of every table, to look over |

The program writes these files:

- `report.txt`: one entry for each problem. Each entry gives the line of
  code, the text, and how far it runs over. It also names the box it should
  stay in and the first screens where the problem was seen. The report ends
  with "0 problem(s)" when all is well.
- `pNNN.bmp`: a picture of the frame where each problem was first seen.
- `progress.txt`: each step of the tour. If the program stops, the last line
  names the screen it was on.

## What the tour covers

Every player is named with 16 W's, the longest and widest name the
program allows (in a tutorial, only you are).

The tour visits each of these screens:

- **Launcher, every game:** at the most players and at the fewest. Every
  rule is also set to its last choice, and the rules box is scrolled to its
  end.
- **How to play, every game:** scrolled all the way through.
- **Settings:** every tab, with an unapplied change and a card-back picture
  that can't be read.
- **The table, every game:** at the most players with the standard rules.
  If the game has a range of player counts or any rule options, it also
  runs at the fewest players with every rule at its last choice.
  - One person plays against computers, and the person's moves are made for
    them.
  - Every end-of-hand box, the Rules panel and (in solitaire) Info are shown.
    So are Skip to the end, the result box and the menu.
  - After 2,500 frames, the rest of the game is played at once.
- **Pass the screen:** one game with two people.
- **Tutorials, every game:** every Next and "Do it for me" is pressed.

## What counts as a problem

The checking build notes every panel, filled box and button as it is drawn.
For each text, its box is the last one drawn under the text's start.

| Problem | Meaning |
|---|---|
| past its box | The text goes past the edge of its box |
| off the screen | The text goes past the screen's edge |
| runs into a box | Text on the table runs into a box drawn before it |
| hidden under a later box | A box drawn later, on the same layer, covers the text |
| button off the screen / past its box | The button itself is outside its box or the screen |
| button label cut short | The kit shortened a button's label with "..." |
| box off the screen | A panel goes past the screen's edge |

Parts of a scrolling list that are cut off by the list's edge don't count.
Three pixels of slack are allowed, because a letter's box is taller than
the letter and a card's shadow is wider than the card.

Pop-ups have their own layers, so they can cover the table on purpose:

- the tutorial box;
- the end-of-hand box, the result box, the menu and the rules (`CT_AUDIT_LAYER`);
- the Settings window.

## How the program keeps text in its box

| What | How it fits |
|---|---|
| Wrapped text (`Gfx::textWrapped`) | A word wider than its column is split, so a long name never runs past the log or a box |
| Single lines (`Gfx::fit`) | A smaller font first, then cut short with "..." (the name being typed keeps its end) |
| Lines with names (`TableScreen::fitNames`) | The players' names in the line are shortened first, so scores and numbers stay |
| Name plates | Each plate takes the room between its neighbours, the sidebar and the log, moving in from the screen's edge before it is cut |
| Sidebar | As wide as its lines, but only up to the nearest cards, labels and name plates |
| Labels over cards | They stay between the neighbouring cards and labels, and rise above a raised card. A label under a name plate is left out |
| The game's buttons | They stay left of the log. If they don't fit, a smaller font first, then narrower buttons |
