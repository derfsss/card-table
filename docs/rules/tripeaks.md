# TriPeaks

Source: the game as described on Wikipedia
(<https://en.wikipedia.org/wiki/Tri_Peaks_(game)>), with the wrapping rule
and scoring from BVS Solitaire's rules page
(<https://www.bvssolitaire.com/rules/tri-peaks.htm>), since Wikipedia gives
neither. pagat.com has no page of its own for TriPeaks. Card Table's own
wording.

## Players and cards

One player, one standard 52-card deck. Aces are low: A, 2 ... Q, K.

## Deal

- **The peaks:** 28 cards in four overlapping rows that make three peaks:
  three cards at the tops, then six, then nine, then a bottom row of ten.
  Each card is half overlapped by the two cards below it. The bottom ten are
  face up; the other 18 are face down.
- **Waste:** one card face up.
- **Stock:** the other 23 cards, face down.

## Play

- A card is **free** when no card overlaps it. A face-down card is turned
  up as soon as it is free.
- A free card may be played onto the waste if it is **one higher or one
  lower** than the waste card, whatever the suit. The ranks **wrap round**:
  a King may go on an Ace and an Ace on a King.
- Play as long a run as you can, up and down: 7, 8, 9, 8, 7...
- When nothing fits (or whenever you choose), turn the top card of the
  stock onto the waste. There is only one pass through the stock.

You win by clearing all three peaks. The game ends when the peaks are
cleared, or when the stock is used up and no card fits.

## Scoring

The score starts at 0.

| Event | Points |
|---|---|
| A card played from the peaks | its place in the run: 1 for the first, 2 for the second, 3 for the third... |
| A card turned from the stock | -5 (and the next run starts again from 1) |
| The first and second peaks cleared (their top cards played) | +15 each |
| The third peak cleared | +30 |

## Options

| Option | Choices (default first) | Effect |
|---|---|---|
| Turning the corner | **yes**, no | Whether an Ace and a King count as next to each other |
| Scoring | **runs**, none | The scoring above, or none (just win or lose) |

## Departures from the source

- Wikipedia doesn't say whether the ranks wrap round, or give scores; Card
  Table follows BVS Solitaire's rules for both.
- BVS takes off 5 points for each card left on the peaks if you stop early;
  Card Table doesn't.
- Wikipedia turns the stock when no card fits; Card Table lets you turn it
  at any time.
- The variants Wikipedia lists (a wild card, all peaks face up, an empty
  waste to start) are not offered.

## Playing in Card Table

- Click a free card to play it onto the waste; click the stock to turn a
  card. Free cards that don't fit now are greyed.
- The score and the length of the current run are shown above the waste.
- **Undo** takes back moves; **Give up** (pressed twice) ends the game.
  **Info** shows the cards left and the score.

## Computer players

In Card Table the computer plays patience only for "Suggest a move" and "Do
it for me" in the tutorial. It never sees the stock or the face-down cards.

- **Beginner** plays any card that fits, and now and then turns the stock
  even when a card would fit.
- **Normal** plays the card that leaves the most cards able to follow it,
  and frees face-down cards.
- **Expert** tries each card it could play: it plays the game out to the
  end a dozen times the Normal way, with the unknown cards (the stock and
  any face-down cards) shuffled differently each time, and plays the card
  that did best on average.

Over 300 deals of the standard game: Beginner leaves 7.5 cards on average
and clears 2% of deals; Normal and Expert both leave about 1.2 and clear
47% and 50%. With most cards face down there is little more to see, so the
Expert is only a little stronger here.
