# Golf

Source: the game as described on Wikipedia
(<https://en.wikipedia.org/wiki/Golf_(patience)>), with the options below.
pagat.com has no page of its own for Golf. Card Table's own wording.

## Players and cards

One player, one standard 52-card deck. Aces are low: A, 2 ... Q, K.

## Deal

- **Tableau:** seven columns of five cards, all face up and overlapping, so
  that only the bottom card of each column (the one nearest you) is free.
- **Waste:** one card face up, to start the waste pile (Wikipedia calls it
  the foundation).
- **Stock:** the other 16 cards, face down.

## Play

- A free card may be played onto the waste if it is **one higher or one
  lower** than the waste card, whatever the suit: a 7 or a 9 on an 8. The
  card under it in its column becomes free.
- Runs go up and down as you like: 8, 9, 10, 9, 8, 7...
- **Nothing may be played on a King.** There is no wrapping round: an Ace
  is not next to a King.
- When nothing fits (or whenever you choose), turn the top card of the
  stock onto the waste. There is only one pass through the stock.

The deal ends when the table is cleared, or when the stock is used up and
no card fits.

## Scoring

As in golf, low is good:

- one point for each card left on the table;
- if the table is cleared, minus one point for each card left in the stock.

With one deal, clearing the table is a win. A round is nine deals ("holes")
with the scores added up; par is 45, and a round of 45 or less counts as a
win.

## Options

| Option | Choices (default first) | Effect |
|---|---|---|
| Playing on a King | **nothing**, a Queen | The variant lets a Queen go on a King |
| Turning the corner | **no**, yes | An Ace and a King count as next to each other, both ways (also lets cards go on a King) |
| Deals | **one**, nine holes | A single deal, or a round of nine with a running total |

## Departures from the source

- **One deal by default.** Wikipedia's game is a round of nine deals; that
  is an option. A single deal is the usual computer game, won by clearing
  the table.
- Wikipedia turns the stock when no card fits; Card Table lets you turn it
  at any time.
- Wikipedia says an impossible deal may be reshuffled; Card Table doesn't
  judge deals, so you play every deal as it comes.
- The jokers-as-wild variant, the empty-waste start, and two-player scoring
  are not offered.

## Playing in Card Table

- Click a free card to play it onto the waste; click the stock to turn a
  card. Cards that don't fit now are greyed.
- With nine holes, the score so far is shown above the waste, and a box
  shows each hole's score when it ends.
- **Undo** takes back moves; **Give up** (pressed twice) ends the game.
  **Info** shows the cards left and the score.

## Computer players

In Card Table the computer plays patience only for "Suggest a move" and "Do
it for me" in the tutorial. It never sees the stock or the order it will
come in.

- **Beginner** plays any card that fits, and now and then turns the stock
  even when a card would fit.
- **Normal** plays the card that leaves the most cards able to follow it.
- **Expert** tries each card it could play: it plays the game out to the
  end a dozen times the Normal way, with the unknown cards (the stock and
  any face-down cards) shuffled differently each time, and plays the card
  that did best on average.

Over 300 deals of the standard game: Beginner leaves 20.2 cards on the
table on average, Normal 11.1 and Expert 7.0; Expert clears about one deal
in 40.
