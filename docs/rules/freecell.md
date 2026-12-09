# FreeCell

Source: the game as described on Wikipedia
(<https://en.wikipedia.org/wiki/FreeCell>), with the options below.
pagat.com has no page of its own for FreeCell: its patience index links to
Michael Keller's FreeCell site. Card Table's own wording.

## Cards and layout

One player, one standard 52-card deck. Aces are low (Ace, 2 ... King).

- **Tableau:** all 52 cards are dealt face up into eight columns: the
  first four get seven cards, the other four get six.
- **Free cells:** four places, each of which may hold any one card.
- **Foundations:** four places, empty at the start.

## Aim

Build all 52 cards onto the foundations: one foundation per suit, from the
Ace up to the King.

## Play

Only one card is moved at a time: the top card of a column, or a card in a
free cell. It may go:

- to a **foundation**, built up in suit from the Ace;
- onto a **column**, built down in alternating colours (a red 7 on a black
  8);
- to an **empty free cell**;
- to an **empty column** (any card).

**Moving several cards at once (supermove):** a run of cards in a column
(descending, alternating colours) may be moved together when there would
be room to do it one card at a time through the free cells and empty
columns. The most cards that can move together is

    (empty free cells + 1) x 2^(empty columns)

and half that when the run is moving into an empty column (that column is
then not counted as empty).

Cards on the foundations stay there.

The game ends when all 52 cards are on the foundations (won), or when you
give up.

## Options (chosen before the game)

| Option | Choices (default first) | Effect |
|---|---|---|
| Free cells | **4**, 3, 2, 1 | Fewer free cells make the game harder |
| Building on the columns | **alternate colours**, same suit | Same suit is Baker's Game, FreeCell's ancestor |
| Moving several cards | **standard** (the supermove limit above), one card at a time, any number | One at a time is the strict rule; any number is "Relaxed FreeCell" |

## Departures

- **Foundations:** Wikipedia doesn't say whether a foundation card may come
  back; Card Table never allows it, as Windows FreeCell plays.
- **Deals:** Card Table deals from its own shuffle, so deal numbers don't
  match the Microsoft deal numbers.
- **No automatic plays:** safe cards are not sent to the foundations by
  themselves. Click a card twice to send it to its foundation.
- **The end:** you click **Give up** when you are stuck; the game ends with
  the count of cards on the foundations.

## Playing in Card Table

- Click a card to pick it up (with the cards on it, up to the number you
  may move), then click a column, a free cell or a foundation. Clicking the
  same card twice sends it to a foundation if it can go.
- **Undo** takes back moves; **Give up** (pressed twice) ends the game.

## Computer players

In Card Table the computer plays solitaire only for "Suggest a move" and
"Do it for me" in the tutorial. It plays safe cards to the foundations and
searches a few thousand positions ahead for a win. It wins about 90% of
deals.
