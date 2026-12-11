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
saves and settings alone. To check card-back names too, put a picture or
two with very long file names in `<folder>/cardbacks/`.

A Debug build is best: it also stops on an out-of-range read. The whole
tour takes about ten minutes on a desktop PC. A window opens, and the
tour ignores the mouse and keys.

| Option | Effect |
|---|---|
| `--audit FOLDER` | Run the tour; the report and pictures go in FOLDER |
| `--audit-only GAME` | Only that game's pages and tables, plus Settings |
| `--audit-pictures` | Also save pictures to look over: every table early on (`<game>-<n>`), the person's first and a later turn (`-turn1`, `-turn2`), the first end-of-hand box (`-pause`) and the table behind it with the box put aside (`-peek`), the result box (`-result`), three tutorial moments (`<game>-tutorial-30/300/900`) and Settings' Cards tab. `-last` marks the run with every rule at its last choice, `-hot` the two-person run |
| `--audit-short-names` | Everyday names (Player, Ada, ...) instead of 16 W's: what most players see |

The program writes these files:

- `report.txt`: its first line gives the number of problems, "0
  problem(s)" when all is well.
  - **Problems:** one entry each. An entry gives the line of code, the text,
    and how far it runs over. It also names the box the text should stay in
    and the first screens where the problem was seen.
  - **Shortened or left out to fit:** these are allowed, but look them over.
    The list covers:
    - every text cut with "...";
    - every line whose names were shortened;
    - every sidebar line or label put on more lines;
    - every label left out;
    - every button row made narrower.

    With everyday names, the list should hold only the Bridge dummy's label
    (its name plate covers it anyway) and any message you planted. With 16
    W's, it should also hold only the names in the launcher's name boxes
    and the Go Fish "Ask" buttons. Nothing else should be cut or left out.
- `pNNN.bmp`: a picture of the frame where each problem was first seen.
- `progress.txt`: each step of the tour. If the program stops, the last line
  names the screen it was on.

## What the tour covers

Every player is named with 16 W's, the longest and widest name the
program allows (in a tutorial, only you are).

The tour visits each of these screens:

- **Launcher, every game:** at the most players and at the fewest. Every
  rule is also set to its last choice, and the rules box is scrolled to its
  end. The first name is shown being typed, with a long error message
  below.
- **How to play, every game:** scrolled all the way through.
- **Settings:** every tab, with an unapplied change, the name being typed,
  and a card-back picture that can't be read.
- **The table, every game:** at every number of players with the standard
  rules. If the game has rule options, it also runs at the fewest players
  with every rule at its last choice.
  - One person plays against computers, and the person's moves are made for
    them.
  - Every end-of-hand box, the Rules panel and (in solitaire) Info are shown.
    So are Skip to the end, the result box and the menu.
  - After 2,500 frames (900 below the most players), the rest of the game
    is played at once.
- **Pass the screen:** one game with two people.
- **Tutorials, every game:** every Next and "Do it for me" is pressed.

## What counts as a problem

The checking build notes every panel, filled box and button as it is drawn.
For each text, its box is the last one drawn under the text's start.

| Problem | Meaning |
|---|---|
| past its box | The text goes past the edge of its box |
| off the screen | The text goes past the screen's edge |
| runs into a box | The text runs into a box drawn before it: on the table, or inside its own box (a button, a card) |
| overlaps other text | Two texts on the same layer overlap |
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
| Name plates | Each plate takes the room between its neighbours, the sidebar, the log and the cards beside it, moving in from the screen's edge. A second line that doesn't fit goes on two lines |
| Sidebar | As wide as its lines, but only up to the nearest cards, labels, scoring tracks and name plates. A line too wide has its names shortened, then goes on more lines |
| Labels over cards (`TableScreen::placeLabel`) | They stay between the neighbouring cards and labels, and rise above a raised card. A label too wide goes on two lines when the space above is free, else it is shortened. A label under a name plate is left out |
| The end-of-hand, result and menu boxes | Opaque, so nothing behind shows through |
| Result box | It grows taller for a long result or many players, so every place is listed |
| Card-back names | Each line is cut to the card's width |
| The game's buttons | They stay left of the log. If they don't fit, a smaller font first, then narrower buttons |
