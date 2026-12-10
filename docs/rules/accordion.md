# Accordion

Source: the game as described on Wikipedia
(<https://en.wikipedia.org/wiki/Accordion_(card_game)>), with the option
below. pagat.com has no page of its own for Accordion: its solitaire index
links to Wikipedia. Card Table's own wording.

## Players and cards

One player, one standard 52-card deck.

## Deal

The whole pack is dealt face up in a single row, one card to a pile. Card
Table wraps the row onto four lines of thirteen, read like a book: left to
right, then on to the next line.

## Play

- A pile may be moved onto the pile **next to it on the left**, or onto
  the pile **three places to its left**, when their top cards are the same
  suit or the same rank. The whole pile moves, so its top card becomes the
  top of the new pile.
- The gap left behind closes up: every pile after it shifts one place to
  the left.
- You are never forced to make a particular move.

The game is won when the whole pack is squeezed into one pile. It ends by
itself when no pile can move. Wikipedia puts the chance of winning at about
one in a hundred; Alfred Sheinwold suggested counting five piles or fewer as
a success.

## Scoring

None: the result is the number of piles left (one is a win).

## Options

| Option | Choices (default first) | Effect |
|---|---|---|
| Dealing | **all at once**, one at a time | One at a time is the original game: cards are dealt from a face-down stock one by one, and the next card may be dealt only when no pile can move |

## Departures from the source

- The row is wrapped onto four lines to fit the screen; the order is
  unchanged.
- The original one-at-a-time game is an option. Wikipedia also mentions
  Culbertson and Goren's version, which lets one more card be dealt before
  deciding on a move; that is not offered.
- Variants with other names (The Queen and Her Lad, Royal Marriage, Nidgi
  Novgorod) are different games and not offered.

## Playing in Card Table

- Click a pile to pick it up (piles that can't move are greyed), then click
  the pile it goes on. If it can go to only one place, clicking it again
  moves it there.
- With one-at-a-time dealing, click the stock to deal when no pile can move.
- **Undo** takes back moves; **Give up** (pressed twice) ends the game.
  **Info** shows the number of piles.

## Computer players

In Card Table the computer plays patience only for "Suggest a move" and "Do
it for me" in the tutorial.

- **Beginner** makes any legal move.
- **Normal** makes the move that leaves the most moves open afterwards,
  preferring the right-hand end of the row.
- **Expert** searches ahead through a few thousand positions (looking only
  at the top cards, which are all that matter) and plays towards the line
  that leaves the fewest piles. With one-at-a-time dealing it cannot see
  the cards still to come.

Over 200 deals dealt all at once: Beginner leaves 11.0 piles on average,
Normal 4.4 and Expert 1.3; the Expert wins about 70% of deals. (Wikipedia's
one in a hundred is for a person playing without searching ahead.)
