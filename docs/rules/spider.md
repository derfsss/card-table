# Spider

Source: the game as described on Wikipedia
(<https://en.wikipedia.org/wiki/Spider_(solitaire)>), with the options
below. pagat.com has no page of its own for Spider. Card Table's own
wording.

## Cards and layout

One player, two 52-card decks shuffled together (104 cards). Aces are low
(Ace, 2 ... King).

- **Tableau:** ten columns, 54 cards. The first four columns get six cards
  each and the other six get five each. Only the top card of each column
  is face up.
- **Stock:** the other 50 cards, face down: five deals of ten.
- **Foundations:** eight places, one for each finished run.

## Aim

Make eight runs, each from King down to Ace in one suit. A finished run
goes off to a foundation by itself.

## Play

- A card may be placed on any card one rank higher, of any suit (a 7 on
  any 8).
- Cards on top of one another move together only if they make a run of
  one suit, going down in rank: the 7♠ and 6♠ on it move together, the 7♠
  and 6♥ on it do not.
- An **empty column** may take any card or any one-suit run.
- When a face-down card is uncovered at the top of a column, it is turned
  face up.
- **The stock:** clicking it deals one card face up onto every column. It
  may be dealt only when no column is empty.
- When a column's top thirteen cards are a King-to-Ace run in one suit, the
  run goes off to a foundation.

The game ends when all eight runs are finished (won), or when you give up.

## Scoring

The Windows (Microsoft Spider Solitaire) score: you start with 500, lose 1
for each move (a deal counts as a move), and gain 100 for each run
finished.

## Options (chosen before the game)

| Option | Choices (default first) | Effect |
|---|---|---|
| Suits | **four**, two, one | The 104 cards are made from fewer suits: two is ♠ and ♥ (four of each), one is eight sets of ♠. Fewer is easier |
| Dealing a new row | **only with no empty column**, any time | "Any time" is Relaxed Spider |
| Scoring | none, **score** | Whether the Windows score above is kept |

## Departures

- **Empty columns, finished runs, turning cards:** Wikipedia's rules don't
  say what may fill an empty column, how a finished run is removed or when
  face-down cards are turned. Card Table follows the usual play: any card
  or one-suit run may fill an empty column, a finished run goes off by
  itself, and an uncovered card turns face up by itself.
- **Scoring:** Windows also takes a point off for each undo; Card Table's
  undo takes back the move and its point, so an undone move costs nothing.
- **The end:** you click **Give up** when you are stuck; the game ends with
  the count of cards on the foundations.

## Playing in Card Table

- Click a card to pick it up (with the cards on it), then click the column
  where it goes. Clicking the same card twice moves it to the best column.
- Click the stock to deal a new row. Finished runs from King to Ace go off
  by themselves.
- **Undo** takes back moves; **Give up** (pressed twice) ends the game.

## Computer players

In Card Table the computer plays solitaire only for "Suggest a move" and
"Do it for me" in the tutorial. It searches a few hundred positions ahead,
valuing finished runs, turned-up cards and same-suit links, and deals when
nothing improves. It wins about 62% of one-suit deals, 15% of two-suit
deals and rarely four. The tutorial uses one suit.
